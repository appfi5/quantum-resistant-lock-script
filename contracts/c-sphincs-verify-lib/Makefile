# c-sphincs-verify-lib — SPHINCS+ (SLH-DSA-128s) verify library as a dlopen
# dep cell, for joyid-lock v2.
#
# Unlike the sibling contracts (standalone lock scripts), this builds a
# shared-library-style PIE ELF (ET_DYN) exporting exactly one symbol:
# verify_signature — see sphincs.syms. joyid-lock loads it at runtime via
# ckb-std's dynamic_loading (CKBDLContext::load_by + lib.get).
#
# Build: make            → build/sphincs_verify_lib (~15KB)
# Test:  make host-test  → native smoke test (ASan+UBSan, 14 checks)
#
# Toolchain (macOS): Homebrew LLVM clang (Apple clang has no RISC-V backend);
# lld comes from a rustup toolchain (brew llvm does not ship lld).
# On Linux: system clang/lld work — `make CC=clang LLD=ld.lld`.

CC := /opt/homebrew/opt/llvm/bin/clang
OBJCOPY := /opt/homebrew/opt/llvm/bin/llvm-objcopy

TOP := $(dir $(abspath $(firstword $(MAKEFILE_LIST))))../..
SPHINCS_REF := $(TOP)/deps/sphincsplus/ref
CKB_C_STDLIB := $(TOP)/deps/ckb-c-stdlib

# lld: prefer `brew install lld`, else ld.lld from a rustup toolchain
LLD := $(shell command -v ld.lld 2>/dev/null)
ifeq ($(LLD),)
LLD := $(firstword $(wildcard $(HOME)/.rustup/toolchains/*/lib/rustlib/*/bin/gcc-ld/ld.lld))
endif

CFLAGS := --target=riscv64 -march=rv64imc_zba_zbb_zbc_zbs \
	-Os -g \
	-fPIC -fPIE -fvisibility=hidden \
	-ffunction-sections -fdata-sections \
	-nostdinc -nostdlib \
	-I $(CKB_C_STDLIB) -I $(CKB_C_STDLIB)/libc \
	-I $(SPHINCS_REF) -I . \
	-DPARAMS=sphincs-sha2-128s -DCKB_VM -DCKB_DECLARATION_ONLY \
	-fno-builtin-printf -fno-builtin-memcmp -fno-builtin-memcpy -fno-builtin-memset \
	-Wall -Wno-unused-function -Wno-nonnull -Wno-nonnull-compare \
	-Wno-unused-but-set-variable -Wno-bitwise-instead-of-logical

# NOTE: no -Wl,-static — it forces ET_EXEC; the dlopen loader requires
# ET_DYN (PIE). gc-sections + dynamic-list keep the export surface minimal.
LDFLAGS := --ld-path=$(LLD) -Wl,-pie -Wl,--gc-sections \
	-Wl,--dynamic-list sphincs.syms

SPX_SRCS := \
	$(SPHINCS_REF)/sign.c \
	$(SPHINCS_REF)/sha2.c \
	$(SPHINCS_REF)/hash_sha2.c \
	$(SPHINCS_REF)/thash_sha2_simple.c \
	$(SPHINCS_REF)/fors.c \
	$(SPHINCS_REF)/wots.c \
	$(SPHINCS_REF)/wotsx1.c \
	$(SPHINCS_REF)/utils.c \
	$(SPHINCS_REF)/utilsx1.c \
	$(SPHINCS_REF)/address.c \
	$(SPHINCS_REF)/merkle.c

OBJS := $(patsubst %.c,build/%.o,$(SPX_SRCS)) build/sphincs_glue.o

LIB := build/sphincs_verify_lib

.PHONY: all clean host-test

all: $(LIB)

$(LIB): $(OBJS) sphincs.syms
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJS)
	$(OBJCOPY) --only-keep-debug $@ $@.debug 2>/dev/null || true
	$(OBJCOPY) --strip-debug --strip-all $@ $@.stripped 2>/dev/null && mv $@.stripped $@ || true

build/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

build/sphincs_glue.o: sphincs_glue.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -rf build

# ---------------------------------------------------------------------------
# Host smoke test (native target): same sphincsplus sources, real
# randombytes from /dev/urandom, ASan+UBSan on. Validates the algorithm and
# the verify_signature glue interface.
# ---------------------------------------------------------------------------
HOSTCC := $(CC)

host-test: $(SPX_SRCS) sphincs_glue.c tests/host_verify_test.c
	@mkdir -p build
	$(HOSTCC) -O1 -g -fsanitize=address,undefined \
		-I $(SPHINCS_REF) -I . -DPARAMS=sphincs-sha2-128s \
		-Wall -Wno-unused-function -Wno-nonnull \
		$(SPX_SRCS) sphincs_glue.c tests/host_verify_test.c \
		-o build/host_verify_test
	./build/host_verify_test
