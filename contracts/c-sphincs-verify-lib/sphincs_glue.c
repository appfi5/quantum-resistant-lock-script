/*
 * c-sphincs-verify-lib: C glue layer exposing a single dynamic-list symbol
 * `verify_signature` for SPHINCS+ (SLH-DSA, FIPS 205) verification.
 *
 * This is a dlopen library (dep cell) consumed by joyid-lock v2 via
 * ckb-std's dynamic loading — NOT a standalone lock script like the
 * sibling contracts in this repo. Calling convention follows joyid's
 * ckb-lib-rsa wrapper (size_t lengths: a 7856-byte signature does not
 * fit in u8).
 *
 * Crypto core: the sphincsplus reference implementation from
 * deps/sphincsplus (upstream 129b72c80e12, the commit pinned by this
 * repo and covered by the ScaleBit audit). Only the verify path is
 * compiled/linked; keygen/sign are dead-stripped via -ffunction-sections
 * + -Wl,--gc-sections, and a randombytes stub (-DCKB_VM) keeps them
 * unrunnable on-chain.
 */

#include <stdint.h>
#include <stddef.h>

#include "api.h"
#include "params.h"

/* Minimal libc for -nostdlib linking (the SPX reference code uses exactly
 * these four symbols; verified via grep). We intentionally do NOT link
 * ckb-c-stdlib's libc/src/impl.c — it drags in _start -> main, which a
 * shared library must not have. */
void *memset(void *dest, int c, size_t n) {
  unsigned char *d = dest;
  while (n-- > 0) {
    *d++ = (unsigned char)c;
  }
  return dest;
}

void *memcpy(void *restrict dest, const void *restrict src, size_t n) {
  unsigned char *d = dest;
  const unsigned char *s = src;
  while (n-- > 0) {
    *d++ = *s++;
  }
  return dest;
}

void *memmove(void *dest, const void *src, size_t n) {
  unsigned char *d = dest;
  const unsigned char *s = src;
  if (d < s) {
    while (n-- > 0) {
      *d++ = *s++;
    }
  } else if (d > s) {
    d += n;
    s += n;
    while (n-- > 0) {
      *--d = *--s;
    }
  }
  return dest;
}

int memcmp(const void *a, const void *b, size_t n) {
  const unsigned char *pa = a;
  const unsigned char *pb = b;
  for (size_t i = 0; i < n; i++) {
    if (pa[i] != pb[i]) {
      return pa[i] < pb[i] ? -1 : 1;
    }
  }
  return 0;
}

#ifdef CKB_VM
/* Stub: keygen/sign paths are intentionally unusable in the RISC-V library.
 * (crypto_sign_keypair / crypto_sign_signature reference this symbol.)
 * Host tests compile this file without CKB_VM and provide a real
 * randombytes themselves. */
int randombytes(unsigned char *output, size_t n) {
  (void)output;
  (void)n;
  return -1;
}
#endif

/*
 * Verify a detached SPHINCS+ (SHA2-128s) signature.
 *
 * Returns 0 on success, non-zero error codes otherwise:
 *   1: invalid public key length (expected SPX_PK_BYTES = 32)
 *   2: invalid signature length (expected SPX_BYTES = 7856)
 *   3: signature verification failed
 *
 * NOTE: unlike ckb-lib-secp256r1 (siglen: u8), lengths are size_t here —
 * a 7856-byte signature does not fit in u8. This mirrors ckb-lib-rsa.
 */
__attribute__((visibility("default")))
int verify_signature(const uint8_t *sig, size_t siglen,
                     const uint8_t *pk, size_t pklen,
                     const uint8_t *msg, size_t msglen) {
  if (pklen != (size_t)SPX_PK_BYTES) {
    return 1;
  }
  if (siglen != (size_t)SPX_BYTES) {
    return 2;
  }
  if (crypto_sign_verify(sig, siglen, msg, msglen, pk)) {
    return 3;
  }
  return 0;
}
