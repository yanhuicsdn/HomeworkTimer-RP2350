#!/usr/bin/env bash
set -euo pipefail

project_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
toolchain_root="${project_root}/.tools/arm-gnu-toolchain-14.2.rel1-darwin-x86_64-arm-none-eabi"
arguments=(-S "$project_root" -B "$project_root/build/firmware" -DCMAKE_BUILD_TYPE=Release)
if [[ -x "$toolchain_root/bin/arm-none-eabi-gcc" ]]; then
    arguments+=("-DPICO_TOOLCHAIN_PATH=$toolchain_root")
fi
if [[ -f "$project_root/build/_deps/picotool/picotoolConfig.cmake" ]]; then
    arguments+=("-Dpicotool_DIR=$project_root/build/_deps/picotool")
fi
cmake "${arguments[@]}" "$@"
cmake --build "$project_root/build/firmware" -j8
