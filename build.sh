#!/usr/bin/env bash
# Git Bash build/test/package script for Naval Design (mirrors build.ps1).
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workspace="$(dirname "$root")"
tool_root="$workspace/.tools"
qt_root="$tool_root/naval-qt/6.8.3/mingw_64"
compiler_root="$tool_root/naval-qt/Tools/mingw1310_64/bin"
prefix="$tool_root/naval-python/Scripts"
build_dir="$root/build"
jobs="${NAVAL_JOBS:-4}"
export PATH="$compiler_root:$qt_root/bin:$PATH"

"$prefix/cmake.exe" -S "$root" -B "$build_dir" -G Ninja \
    "-DCMAKE_MAKE_PROGRAM=$prefix/ninja.exe" \
    "-DCMAKE_CXX_COMPILER=$compiler_root/g++.exe" \
    "-DCMAKE_PREFIX_PATH=$qt_root" \
    -DCMAKE_BUILD_TYPE=Release
"$prefix/cmake.exe" --build "$build_dir" --parallel "$jobs"
"$prefix/ctest.exe" --test-dir "$build_dir" --output-on-failure

if [[ "${1:-}" == "--package" ]]; then
    dist="$root/dist"
    mkdir -p "$dist/examples"
    cp -f "$build_dir/naval_desktop.exe" "$build_dir/naval_cli.exe" "$dist/"
    "$qt_root/bin/windeployqt.exe" --release --qmldir "$root/ui" --no-translations "$dist/naval_desktop.exe"
    cp -f "$qt_root/plugins/platforms/qoffscreen.dll" "$dist/platforms/"
    cp -f "$compiler_root/libstdc++-6.dll" "$compiler_root/libgcc_s_seh-1.dll" "$compiler_root/libwinpthread-1.dll" "$dist/"
    cp -f "$root/README.md" "$root/VALIDATION.md" "$root/REVIEW.md" "$dist/"
    cp -f "$root/examples/box.json" "$root/examples/box-trim.json" "$root/examples/armament-box.json" "$dist/examples/"
    "$dist/naval_cli.exe" example "$dist/examples/wigley.json"
fi
