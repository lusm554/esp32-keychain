#!/bin/sh
set -eu

preview_dir=$(CDPATH= cd "$(dirname "$0")" && pwd)
build_dir=$(mktemp -d "${TMPDIR:-/tmp}/esp32-lily-check.XXXXXX")
trap 'rm -rf "$build_dir"' EXIT

xcrun clang++ -std=c++17 -Wall -Wextra -Werror -DESP32_PREVIEW \
  -I "$preview_dir/tests" -I "$preview_dir" "$preview_dir/tests/LilyCheck.cpp" \
  -o "$build_dir/LilyCheck"
"$build_dir/LilyCheck"
