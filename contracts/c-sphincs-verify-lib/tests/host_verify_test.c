/*
 * Host (x86/arm64) smoke test for the SPHINCS+ verify path and the
 * verify_signature glue interface.
 *
 * Compiles the SAME source files as the RISC-V library (minus CKB_VM),
 * generates a keypair + signature on the host, then verifies through
 * the exported verify_signature() interface — the exact entry point
 * joyid-lock will call after dlopen.
 *
 * Run: make host-test
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "api.h"

int verify_signature(const uint8_t *sig, size_t siglen,
                     const uint8_t *pk, size_t pklen,
                     const uint8_t *msg, size_t msglen);

/* Real random source for the host build (the RISC-V library stubs this
 * out under CKB_VM; sign/keypair are dead code there). */
int randombytes(unsigned char *x, size_t n) {
  FILE *f = fopen("/dev/urandom", "rb");
  if (!f) return -1;
  size_t got = fread(x, 1, n, f);
  fclose(f);
  return got == n ? 0 : -1;
}

static int failures = 0;
#define CHECK(desc, cond)                                                     \
  do {                                                                        \
    if (cond) {                                                               \
      printf("PASS: %s\n", desc);                                             \
    } else {                                                                  \
      printf("FAIL: %s\n", desc);                                             \
      failures++;                                                             \
    }                                                                         \
  } while (0)

int main(void) {
  printf("SPX_PK_BYTES = %d, SPX_BYTES = %d\n", SPX_PK_BYTES, SPX_BYTES);

  uint8_t pk[SPX_PK_BYTES];
  uint8_t sk[SPX_SK_BYTES];
  uint8_t sig[SPX_BYTES];
  size_t siglen;

  CHECK("keypair", crypto_sign_keypair(pk, sk) == 0);

  uint8_t msg[48];
  for (size_t i = 0; i < sizeof(msg); i++) {
    msg[i] = (uint8_t)(i * 7 + 3);
  }

  CHECK("sign", crypto_sign_signature(sig, &siglen, msg, sizeof(msg), sk) == 0);
  CHECK("signature length == SPX_BYTES", siglen == SPX_BYTES);

  /* 1. valid signature through the glue interface */
  CHECK("verify_signature(valid) == 0",
        verify_signature(sig, siglen, pk, SPX_PK_BYTES, msg, sizeof(msg)) == 0);

  /* 2. tampered message */
  uint8_t bad_msg[48];
  memcpy(bad_msg, msg, sizeof(msg));
  bad_msg[0] ^= 1;
  CHECK("verify_signature(tampered msg) != 0",
        verify_signature(sig, siglen, pk, SPX_PK_BYTES, bad_msg, sizeof(bad_msg)) != 0);

  /* 3. tampered signature */
  uint8_t bad_sig[SPX_BYTES];
  memcpy(bad_sig, sig, sizeof(sig));
  bad_sig[SPX_BYTES / 2] ^= 1;
  CHECK("verify_signature(tampered sig) != 0",
        verify_signature(bad_sig, siglen, pk, SPX_PK_BYTES, msg, sizeof(msg)) != 0);

  /* 4. wrong public key */
  uint8_t pk2[SPX_PK_BYTES];
  CHECK("keypair #2", crypto_sign_keypair(pk2, sk) == 0);
  CHECK("verify_signature(wrong pk) != 0",
        verify_signature(sig, siglen, pk2, SPX_PK_BYTES, msg, sizeof(msg)) != 0);

  /* 5. length guards */
  CHECK("verify_signature(bad pk len) == 1",
        verify_signature(sig, siglen, pk, SPX_PK_BYTES + 1, msg, sizeof(msg)) == 1);
  CHECK("verify_signature(bad sig len) == 2",
        verify_signature(sig, siglen - 1, pk, SPX_PK_BYTES, msg, sizeof(msg)) == 2);

  /* 6. zero-length arguments hit the pklen guard first (returns 1) */
  CHECK("verify_signature(zero args) == 1",
        verify_signature(NULL, 0, NULL, 0, NULL, 0) == 1);

  /* second keypair signs a different message, cross-verify */
  uint8_t msg2[1] = {0xAB};
  uint8_t sig2[SPX_BYTES];
  size_t sig2len;
  CHECK("sign #2", crypto_sign_signature(sig2, &sig2len, msg2, 1, sk) == 0);
  CHECK("verify_signature #2 valid",
        verify_signature(sig2, sig2len, pk2, SPX_PK_BYTES, msg2, 1) == 0);
  CHECK("sig #2 does not verify under msg",
        verify_signature(sig2, sig2len, pk2, SPX_PK_BYTES, msg, sizeof(msg)) != 0);

  printf(failures == 0 ? "ALL PASS\n" : "%d FAILURE(S)\n", failures);
  return failures == 0 ? 0 : 1;
}
