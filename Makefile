# make test T=... build and run the given host tests
# make lha        dist/amix.lha, to install on an Amiga
# make check      everything: the tests on this machine, and on emulated Amigas
#                 (needs fs-uae, xvfb-run, ffmpeg, Kickstart ROMs, Workbench disks
#                 and LhA for the Amiga: see tests/amiga/emulator.py
#                 and test_install.py). Faster with -j16.

CC_HOST  = gcc
CC_AMIGA = m68k-amigaos-gcc
WARN     = -std=gnu11 -Wall -Wextra -Wno-pointer-sign
HOST_FLAGS = $(WARN) -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -Isrc -Itests

# One build for every machine, from a plain 68000 up.
AMIGA_FLAGS = $(WARN) -O2 -m68000 -mcrt=nix20 -Isrc -Itests

CORE    = $(wildcard src/*.c)
HEADERS = $(wildcard src/*.h tests/*.h tests/host/*.h)
TESTS   = $(wildcard tests/test_*.c)
HOST_OBJ = $(CORE:src/%.c=build/host/%.o) $(patsubst tests/host/%.c,build/host/host_%.o,$(wildcard tests/host/*.c)) build/host/harness.o build/host/typing.o build/host/failing.o

test_binaries = $(patsubst tests/%.c,build/host/%,$(1))

# make compare    play random keys in amix and in the real Helix, and compare
# make compare-colours FILES="a.c b.cpp"    colour these in both, and compare

.PHONY: test check lha host-tests amiga-tests window-tests install-tests compare compare-colours clean
.SECONDARY:

test: $(call test_binaries,$(T))
	@for t in $^; do $$t || exit 1; done

host-tests: $(call test_binaries,$(TESTS))
	@for t in $^; do $$t || exit 1; done

# The last ones by themselves, as too many emulators at once are too slow.
check: host-tests amiga-tests window-tests
	$(MAKE) install-tests

# The themes that amix has in itself, as strings of C.
build/themes.h: $(wildcard themes/*.toml)
	@mkdir -p $(@D)
	for f in $^; do \
		echo "{\"$$(basename $$f .toml)\","; \
		sed 's/\\/\\\\/g; s/"/\\"/g; s/^/"/; s/$$/\\n"/' $$f; \
		echo "},"; \
	done > $@

build/host/theme_files.o build/amiga/theme_files.o: build/themes.h

build/tutor.h: src/tutor.txt
	@mkdir -p $(@D)
	sed 's/\\/\\\\/g; s/"/\\"/g; s/^/"/; s/$$/\\n"/' $< > $@

build/host/typed_files.o build/amiga/typed_files.o: build/tutor.h

build/host/%.o: src/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(CC_HOST) $(HOST_FLAGS) -c -o $@ $<

build/host/host_%.o: tests/host/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(CC_HOST) $(HOST_FLAGS) -c -o $@ $<

build/host/host_platform_host.o: HOST_FLAGS += -include tests/failing_names.h

build/host/harness.o build/host/typing.o build/host/failing.o: build/host/%.o: tests/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(CC_HOST) $(HOST_FLAGS) -c -o $@ $<

build/host/test_shell: | build/host/helper
build/host/helper: tests/helper.c
	$(CC_HOST) $(WARN) -o $@ $<

build/host/test_%: tests/test_%.c $(HOST_OBJ)
	$(CC_HOST) $(HOST_FLAGS) -o $@ $^

# ---- The Amiga

AMIGA_CORE = $(CORE:src/%.c=build/amiga/%.o)
AMIGA_TEST_OBJ = $(AMIGA_CORE) $(addprefix build/amiga/tests/,harness.o typing.o failing.o amiga/disk_amiga.o platform_amiga.o clipboard_amiga.o shell_amiga.o)
AMIGA_TESTS = $(TESTS:tests/%.c=build/amiga/tests/%) build/amiga/tests/test_disks

build/amiga/%.o: src/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(CC_AMIGA) $(AMIGA_FLAGS) -c -o $@ $<

build/amiga/amiga/%.o: src/amiga/%.c $(HEADERS) $(wildcard src/amiga/*.h)
	@mkdir -p $(@D)
	$(CC_AMIGA) $(AMIGA_FLAGS) -c -o $@ $<

build/amiga/amix: $(AMIGA_CORE) $(patsubst src/amiga/%.c,build/amiga/amiga/%.o,$(wildcard src/amiga/*.c))
	$(CC_AMIGA) $(AMIGA_FLAGS) -s -o $@ $^

build/amiga/tests/platform_amiga.o build/amiga/tests/clipboard_amiga.o build/amiga/tests/shell_amiga.o: build/amiga/tests/%.o: src/amiga/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(CC_AMIGA) $(AMIGA_FLAGS) -include tests/failing_names.h -c -o $@ $<

build/amiga/tests/%.o: tests/%.c $(HEADERS)
	@mkdir -p $(@D)
	$(CC_AMIGA) $(AMIGA_FLAGS) -c -o $@ $<

build/amiga/tests/test_%: build/amiga/tests/test_%.o $(AMIGA_TEST_OBJ)
	$(CC_AMIGA) $(AMIGA_FLAGS) -o $@ $^

build/amiga/tests/test_disks: build/amiga/tests/amiga/test_disks.o $(AMIGA_TEST_OBJ)
	$(CC_AMIGA) $(AMIGA_FLAGS) -o $@ $^

build/amiga/tests/helper: tests/helper.c
	$(CC_AMIGA) $(AMIGA_FLAGS) -s -o $@ $^

build/amiga/tests/prepare: tests/amiga/prepare.c
	$(CC_AMIGA) $(AMIGA_FLAGS) -o $@ $^

build/amiga/tests/drive: build/amiga/tests/amiga/drive.o build/amiga/key.o build/amiga/memory.o build/amiga/amiga/clipboard_amiga.o
	$(CC_AMIGA) $(AMIGA_FLAGS) -o $@ $^

# The same tests again, on emulated Amigas.
amiga-tests: $(AMIGA_TESTS) build/amiga/tests/prepare build/amiga/tests/helper
	python3 tests/amiga/run_tests.py $(AMIGA_TESTS)

window-tests: build/amiga/amix build/amiga/tests/drive build/amiga/tests/helper
	python3 tests/amiga/test_window.py

lha: dist/amix.lha

# Everything in one drawer. The old header is the one that every LhA reads.
dist/amix.lha: build/amiga/amix LICENSE $(wildcard package/*)
	@mkdir -p $(@D)
	rm -rf build/amix $@
	mkdir build/amix
	cp $^ build/amix
	cd build && lha a0gq2 ../$@ amix

install-tests: dist/amix.lha build/amiga/tests/drive build/amiga/tests/prepare
	python3 tests/amiga/test_install.py

# Not part of check: needs Helix itself on this machine.
compare: build/host/play
	python3 tests/compare/compare_helix.py $(CASES)

compare-colours: build/host/colours
	python3 tests/compare/compare_colours.py $(FILES)

build/host/play build/host/colours: build/host/%: tests/compare/%.c $(filter-out build/host/harness.o,$(HOST_OBJ)) build/host/harness_only.o
	$(CC_HOST) $(HOST_FLAGS) -o $@ $^

build/host/harness_only.o: tests/harness.c $(HEADERS)
	@mkdir -p $(@D)
	$(CC_HOST) $(HOST_FLAGS) -Dmain=harness_main -Dtests=no_tests -c -o $@ $<

clean:
	rm -rf build
