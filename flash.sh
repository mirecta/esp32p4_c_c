#!/bin/bash
set -e
cd "$(dirname "$0")"

EMBUILD=".embuild/espressif"
BUILD_DIR=$(find target/riscv32imafc-esp-espidf/debug/build/esp-idf-sys-*/out/build -maxdepth 0 2>/dev/null | head -1)
if [ -z "$BUILD_DIR" ]; then
    echo "ESP-IDF build dir not found, running full cargo build first"
    ~/.cargo/bin/cargo +esp build
    BUILD_DIR=$(find target/riscv32imafc-esp-espidf/debug/build/esp-idf-sys-*/out/build -maxdepth 0 | head -1)
fi

OUT_DIR="$(cd "$(dirname "$BUILD_DIR")" && pwd)"

export CMAKE_PREFIX_PATH=""
export ESP_ROM_ELF_DIR="$PWD/$EMBUILD/tools/esp-rom-elfs/20241011/"
export EXTRA_COMPONENT_DIRS="$PWD/components/vanillatd"
export IDF_COMPONENT_MANAGER="1"
export IDF_PATH="$PWD/$EMBUILD/esp-idf/v5.5.4"
export IDF_TARGET="esp32p4"
export IDF_TOOLS_PATH="$PWD/$EMBUILD"
export LC_ALL="C"
export PROJECT_DIR="$PWD"
export SDKCONFIG_DEFAULTS="$OUT_DIR/gen-sdkconfig.defaults;$PWD/sdkconfig.defaults"
export PATH="$PWD/$EMBUILD/tools/esp-clang/esp-19.1.2_20250312/esp-clang/bin:$PWD/$EMBUILD/tools/riscv32-esp-elf/esp-14.2.0_20260121/riscv32-esp-elf/bin:$PWD/$EMBUILD/tools/cmake/3.30.2/bin:$PWD/$EMBUILD/tools/ninja/1.12.1:$PWD/$EMBUILD/python_env/idf5.5_py3.13_env/bin:$PATH"

cmake --build "$BUILD_DIR" --config Debug --parallel "$(nproc)"
touch src/main.rs
~/.cargo/bin/cargo +esp run
