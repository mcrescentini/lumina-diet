BUILD_DIR ?= build
CMAKE_FLAGS ?= -G Ninja -DCMAKE_BUILD_TYPE=Release

.PHONY: all core go test test-core test-go lint clean

all: core go

$(BUILD_DIR)/build.ninja:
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

# Optional video tests need ffmpeg; the CLI binary goes to $(BUILD_DIR)/bin/dlumina.
