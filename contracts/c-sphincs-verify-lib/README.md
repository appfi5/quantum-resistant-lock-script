# c-sphincs-verify-lib

SPHINCS+ (SLH-DSA-128s, FIPS 205) **verify library** built as a dlopen dep
cell, consumed by joyid-lock v2 via ckb-std's dynamic loading. Unlike the
sibling contracts in this repo (standalone lock scripts), this produces a
shared-library-style PIE ELF (ET_DYN) exporting exactly one symbol:
`verify_signature`.

```c
int verify_signature(const uint8_t *sig, size_t siglen,
                     const uint8_t *pk, size_t pklen,
                     const uint8_t *msg, size_t mlen);
// 0 = valid; 1 = bad pk length (expect 32); 2 = bad sig length
// (expect 7856); 3 = verification failed
```

## Build / test

```sh
make            # → build/sphincs_verify_lib (~15KB, ET_DYN, single export)
make host-test  # native smoke test through the glue interface (ASan+UBSan)
```

Requires `deps/sphincsplus` and `deps/ckb-c-stdlib` submodules
(`git submodule update --init`). Toolchain notes in the Makefile header.

## Design

- **crypto core**: `deps/sphincsplus/ref` (upstream `129b72c80e12`, the
  commit pinned by this repo and covered by the ScaleBit audit) — compiled
  **unmodified**; all of this contract's own code lives in `sphincs_glue.c`.
- **verify-only**: keygen/sign are dead-stripped
  (`-ffunction-sections` + `-Wl,--gc-sections`); `randombytes` is a
  `-DCKB_VM`-guarded stub so those paths cannot run on-chain.
- **single parameter set** (SHA2-128s, simple THASH, chosen via the
  upstream `-DPARAMS` mechanism): volume matters — cell data costs 1
  CKB/byte (the all-in-one C lock is 206KB ≈ 200K CKB; this library is
  ~15KB).
- **minimal libc in the glue** (memset/memcpy/memmove/memcmp):
  ckb-c-stdlib's `impl.c` is deliberately NOT linked — it drags in
  `_start -> main`, which a library must not have.
- **size_t lengths** (not u8): mirrors joyid's ckb-lib-rsa convention;
  a 7856-byte signature does not fit in u8.

## Consumer

joyid-contract references the built ELF by data hash
(`ScriptHashType::Data`, precomputed by the `ckb-lib-sphincs` Rust
crate's build.rs) and passes it in `cell_deps`. See
`ckb-lib-sphincs/README.md` in the joyid-contract repo.
