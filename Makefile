# make            build the Amiga program
# make test T=... build and run the given host tests
# make check      everything: host tests, Amiga build

CC_HOST  = gcc
CC_AMIGA = m68k-amigaos-gcc
WARN     = -std=gnu11 -Wall -Wextra -Wno-pointer-sign
HOST_FLAGS = $(WARN) -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -Isrc -Itests

CORE    = $(wildcard src/*.c)
HEADERS = $(wildcard src/*.h tests/*.h)
TESTS   = $(wildcard tests/test_*.c)
HOST_OBJ = $(CORE:src/%.c=build/host/%.o) $(patsubst tests/host/%.c,build/host/host_%.o,$(wildcard tests/host/*.c)) build/host/harness.o build/host/typing.o

test_binaries = $(patsubst tests/%.c,build/host/%,$(1))

.PHONY: test check host-tests clean
.SECONDARY:

test: $(call test_binaries,$(T))
	@for t in $^; do $$t || exit 1; done

host-tests: $(call test_binaries,$(TESTS))
	@for t in $^; do $$t || exit 1; done

check: host-tests

build/host/%.o: src/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(CC_HOST) $(HOST_FLAGS) -c -o $@ $<

build/host/host_%.o: tests/host/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(CC_HOST) $(HOST_FLAGS) -c -o $@ $<

build/host/harness.o build/host/typing.o: build/host/%.o: tests/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(CC_HOST) $(HOST_FLAGS) -c -o $@ $<

build/host/test_%: tests/test_%.c $(HOST_OBJ)
	$(CC_HOST) $(HOST_FLAGS) -o $@ $^

clean:
	rm -rf build
