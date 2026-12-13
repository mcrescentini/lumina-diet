BUILD_DIR ?= build
# Libraries come from packaging/deps/sources, built once into third_party/prefix by
# packaging/deps/build-deps.sh (make deps): nothing from Homebrew or the distribution.
OS := $(shell uname -s | tr '[:upper:]' '[:lower:]')
ARCH := $(shell uname -m)
PREFIX := $(CURDIR)/third_party/prefix/$(OS)-$(ARCH)
export PKG_CONFIG_PATH := $(PREFIX)/lib/pkgconfig$(if $(PKG_CONFIG_PATH),:$(PKG_CONFIG_PATH))
ifeq ($(OS),darwin)
export PKG_CONFIG_LIBDIR := $(PREFIX)/lib/pkgconfig
endif
# rpath only on macOS/Linux; on Windows (MSYS2) the DLLs are found through PATH.
ifeq (,$(findstring _nt,$(OS)))
export CGO_LDFLAGS := -Wl,-rpath,$(PREFIX)/lib $(CGO_LDFLAGS)
endif
CMAKE_FLAGS ?= -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=$(PREFIX)

.PHONY: all deps core go test test-core test-go lint clean mac linux

all: core go

deps: $(PREFIX)/lib/pkgconfig/libheif.pc

$(PREFIX)/lib/pkgconfig/libheif.pc:
	packaging/deps/build-deps.sh

$(BUILD_DIR)/build.ninja: | deps
	cmake -S . -B $(BUILD_DIR) $(CMAKE_FLAGS)

core: $(BUILD_DIR)/build.ninja
	cmake --build $(BUILD_DIR)

go: core
	go build -o $(BUILD_DIR)/bin/ ./cmd/...

test: test-core test-go

test-core: core
	ctest --test-dir $(BUILD_DIR) --output-on-failure

test-go: core
	go test ./...

lint:
	go vet ./...

clean:
	rm -rf $(BUILD_DIR)

mac:    # Universal DMG in dist/
	packaging/macos/package.sh

linux:  # Linux packages in dist/, built in Docker (amd64 + arm64)
	packaging/linux/build-docker.sh

# Optional video tests need ffmpeg; the CLI binary goes to $(BUILD_DIR)/bin/dlumina.
