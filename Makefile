.PHONY: all configure build run clean

BUILD_DIR ?= build

all: build

configure:
	cmake -S . -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=Release

build: configure
	cmake --build $(BUILD_DIR) --parallel

run: build
	./$(BUILD_DIR)/game

clean:
	cmake -E rm -rf $(BUILD_DIR)
