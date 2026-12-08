CMAKE ?= cmake
BUILD ?= build

.PHONY: all release test asan tsan bench install clean
all: release

release:
	$(CMAKE) -S . -B $(BUILD)/release -DCMAKE_BUILD_TYPE=Release
	$(CMAKE) --build $(BUILD)/release --parallel

test: release
	ctest --test-dir $(BUILD)/release --output-on-failure

asan:
	$(CMAKE) -S . -B $(BUILD)/asan -DCMAKE_BUILD_TYPE=Debug -DSANITIZE=address,undefined
	$(CMAKE) --build $(BUILD)/asan --parallel
	ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 ctest --test-dir $(BUILD)/asan --output-on-failure

tsan:
	$(CMAKE) -S . -B $(BUILD)/tsan -DCMAKE_BUILD_TYPE=Debug -DSANITIZE=thread
	$(CMAKE) --build $(BUILD)/tsan --parallel
	TSAN_OPTIONS=halt_on_error=1 ctest --test-dir $(BUILD)/tsan --output-on-failure

bench: release
	$(BUILD)/release/bench_charade
	$(BUILD)/release/bench_extras

install: release
	$(CMAKE) --install $(BUILD)/release

clean:
	$(CMAKE) -E remove_directory $(BUILD)
