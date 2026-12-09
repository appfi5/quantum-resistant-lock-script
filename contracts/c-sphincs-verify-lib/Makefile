# c-sphincs-verify-lib — SPHINCS+ (SLH-DSA-128s) verify library as a dlopen
# dep cell, for joyid-lock v2.
#
# Builds INSIDE the nervos/ckb-riscv-gnu-toolchain docker image (pinned by
# digest) — the same toolchain that builds ckb-miscellaneous-scripts'
# libraries. Two reasons (Bugbot 20261209-review):
#   1. GNU ld's default layout merges rodata into the text segment, so the
#      executable PT_LOAD starts page-aligned — REQUIRED by ckb-std's
#      dlopen (its loader maps the exec segment with vaddr rounded down to
#      RISCV_PGSIZE; a non-aligned p_vaddr misaligns fetch vs data ->
#      InvalidInstruction). rust-lld 19 emits a separate-code 3-segment
#      layout and IGNORES -z noseparate-code on riscv.
#   2. Reproducibility: the data hash is the library's identity on-chain;
#      pinning the whole toolchain (not just "some local clang") is what
#      lets multiple signers agree on data_hash (see the Maintenance SOP).
#
# Build:  make            (docker required)
# Test:   make host-test  (native smoke test, ASan+UBSan; no docker needed)

DOCKER_IMAGE := nervos/ckb-riscv-gnu-toolchain@sha256:aae8a3f79705f67d505d1f1d5ddc694a4fd537ed1c7e9622420a470d59ba2ec3

TOP := $(dir $(abspath $(firstword $(MAKEFILE_LIST))))../..
# host-side path of the repo root, mounted into the container at /code
REPO_ROOT := $(abspath $(TOP))
WORKDIR := /code/contracts/c-sphincs-verify-lib

RISCV_CC := riscv64-unknown-linux-gnu-gcc
RISCV_OBJCOPY := riscv64-unknown-linux-gnu-objcopy

# Include paths refer to the IN-CONTAINER locations (/code/...)
CFLAGS := -Os -g \
	-fPIC -fPIE -fvisibility=hidden \
	-ffunction-sections -fdata-sections \
	-nostdinc -nostdlib -nostartfiles \
	-I ../../deps/ckb-c-stdlib -I ../../deps/ckb-c-stdlib/libc \
	-I ../../deps/sphincsplus/ref -I . \
	-DPARAMS=sphincs-sha2-128s -DCKB_VM -DCKB_DECLARATION_ONLY -MMD -MP \
	-fno-builtin-printf -fno-builtin-memcmp -fno-builtin-memcpy -fno-builtin-memset \
	-Wall -Wno-unused-function -Wno-nonnull -Wno-nonnull-compare \
	-Wno-unused-but-set-variable

# Mirrors ckb-miscellaneous-scripts' library link line (rsa_sighash_all):
# no -Wl,-static (forces ET_EXEC); -pie keeps ET_DYN; dynamic-list exports
# exactly one symbol; gc-sections dead-strips keygen/sign.
LDFLAGS := -fPIC -fPIE -pie -Wl,--gc-sections -Wl,--dynamic-list sphincs.syms

SPX_SRCS := \
	../../deps/sphincsplus/ref/sign.c \
	../../deps/sphincsplus/ref/sha2.c \
	../../deps/sphincsplus/ref/hash_sha2.c \
	../../deps/sphincsplus/ref/thash_sha2_simple.c \
	../../deps/sphincsplus/ref/fors.c \
	../../deps/sphincsplus/ref/wots.c \
	../../deps/sphincsplus/ref/wotsx1.c \
	../../deps/sphincsplus/ref/utils.c \
	../../deps/sphincsplus/ref/utilsx1.c \
	../../deps/sphincsplus/ref/address.c \
	../../deps/sphincsplus/ref/merkle.c

# P2 fix (follow-up review 2026-12-09): object paths MUST stay inside
# build/ — naive `build/%.o: %.c` on `../../deps/...` sources expands to
# build/../../deps/... which escapes to contracts/deps/ and survives
# `make clean`, mixing stale objects into later links. Map explicitly.
SPX_OBJS := $(patsubst ../../deps/sphincsplus/ref/%.c,build/sphincsplus/%.o,$(SPX_SRCS))
OBJS := $(SPX_OBJS) build/sphincs_glue.o

LIB := build/sphincs_verify_lib

.PHONY: all clean host-test

all: $(LIB)

# Everything compiles and links inside the container; only objcopy output
# lands back on the host via the mounted volume.
$(LIB): $(OBJS) sphincs.syms Makefile
	docker run --rm -v "$(REPO_ROOT):/code" --workdir $(WORKDIR) $(DOCKER_IMAGE) \
		bash -c 'set -e; $(RISCV_CC) $(CFLAGS) $(LDFLAGS) -o $(LIB) $(OBJS) && \
		$(RISCV_OBJCOPY) --only-keep-debug $(LIB) $(LIB).debug && \
		$(RISCV_OBJCOPY) --strip-debug --strip-all $(LIB) $(LIB).stripped && \
		mv $(LIB).stripped $(LIB)'

# .o files also build in-container (same toolchain for compile and link —
# required for cross-machine data-hash reproducibility).
build/sphincsplus/%.o: ../../deps/sphincsplus/ref/%.c Makefile
	@mkdir -p $(dir $@)
	docker run --rm -v "$(REPO_ROOT):/code" --workdir $(WORKDIR) $(DOCKER_IMAGE) \
		$(RISCV_CC) $(CFLAGS) -c -o $@ $<

build/sphincs_glue.o: sphincs_glue.c Makefile
	@mkdir -p $(dir $@)
	docker run --rm -v "$(REPO_ROOT):/code" --workdir $(WORKDIR) $(DOCKER_IMAGE) \
		$(RISCV_CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -rf build

# ---------------------------------------------------------------------------
# Host smoke test (native, NO docker): same sphincsplus sources, real
# randombytes from /dev/urandom, ASan+UBSan on. Validates the algorithm and
# the verify_signature glue interface.
# ---------------------------------------------------------------------------
HOSTCC := /opt/homebrew/opt/llvm/bin/clang

host-test: sphincs_glue.c tests/host_verify_test.c $(SPX_SRCS)
	@mkdir -p build
	$(HOSTCC) -O1 -g -fsanitize=address,undefined \
		-I ../../deps/sphincsplus/ref -I . -DPARAMS=sphincs-sha2-128s \
		-Wall -Wno-unused-function -Wno-nonnull \
		$(SPX_SRCS) sphincs_glue.c tests/host_verify_test.c \
		-o build/host_verify_test
	./build/host_verify_test

# Auto-generated header dependencies (-MMD -MP). Paths are relative and
# identical inside/outside the container (same workdir), so the .d files
# are portable across the docker boundary.
-include $(SPX_OBJS:.o=.d) build/sphincs_glue.d
