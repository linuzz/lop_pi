#!/bin/bash
# Cross-compila o lop_pi para Android arm64-v8a (API 21) e gera o
# tarball do Plugin Manager. O wxQt estático e o libgorp.so da API 1.18
# vêm de bdbcat/OCPNAndroidCommon. O NDK é o r26d, salvo NDK_HOME.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
CACHE="${LOP_ANDROID_CACHE:-$ROOT/.cache/android}"
NDK_VERSION="r26d"
NDK="${NDK_HOME:-$CACHE/android-ndk-$NDK_VERSION}"
COMMON="${LOP_ANDROID_COMMON:-$CACHE/OCPNAndroidCommon}"
BUILD="${LOP_ANDROID_BUILD:-$ROOT/build-android}"

mkdir -p "$CACHE"

if [ ! -x "$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android21-clang++" ]; then
  archive="$CACHE/android-ndk-${NDK_VERSION}-linux.zip"
  echo "baixando Android NDK ${NDK_VERSION}"
  curl -fL --retry 5 --retry-delay 4 -o "$archive" \
    "https://dl.google.com/android/repository/android-ndk-${NDK_VERSION}-linux.zip"
  unzip -q "$archive" -d "$CACHE"
  rm -f "$archive"
fi

if [ ! -f "$COMMON/opencpn/API-118/libarm64/libgorp.so" ]; then
  echo "obtendo OCPNAndroidCommon (wxQt estático e libgorp API 1.18)"
  rm -rf "$COMMON"
  git clone --depth 1 --filter=blob:none --sparse \
    https://github.com/bdbcat/OCPNAndroidCommon.git "$COMMON"
  git -C "$COMMON" sparse-checkout set --no-cone \
    wxWidgets/include \
    wxWidgets/libarm64/wx/include \
    opencpn/API-118/libarm64/libgorp.so \
    qt5/build_arm64_O3/qtbase/include \
    qt5/build_arm64_O3/qtbase/src \
    qt5/qtbase \
    qt5/build_arm64_O3/qtbase/lib/libQt5Core.so \
    qt5/build_arm64_O3/qtbase/lib/libQt5Gui.so \
    qt5/build_arm64_O3/qtbase/lib/libQt5Widgets.so \
    qt5/build_arm64_O3/qtbase/lib/libQt5OpenGL.so \
    qt5/build_arm64_O3/qtbase/lib/libQt5AndroidExtras.so
fi

test -f "$COMMON/wxWidgets/include/wx/wx.h"
test -f "$COMMON/qt5/build_arm64_O3/qtbase/lib/libQt5Core.so"

export NDK_HOME="$NDK"
cmake -S "$ROOT" -B "$BUILD" \
  -DCMAKE_TOOLCHAIN_FILE="$ROOT/cmake/android-aarch64-toolchain.cmake" \
  -DCMAKE_BUILD_TYPE=Release \
  -DLOP_BUILD_TESTS=OFF \
  -DLOP_ANDROID_COMMON="$COMMON" \
  -DLOP_VERSION_SUFFIX="${LOP_VERSION_SUFFIX:-}" \
  -DLOP_FILE_SUFFIX="${LOP_FILE_SUFFIX:-}" \
  -DLOP_TARBALL_BASE_URL="${LOP_TARBALL_BASE_URL:-}"
cmake --build "$BUILD" -j"$(nproc)"
cmake --build "$BUILD" --target package_plugin

shopt -s nullglob
packages=("$BUILD"/lop_pi-*_android-arm64-16-arm64.tar.gz)
test "${#packages[@]}" -eq 1
echo "tarball: ${packages[0]}"
