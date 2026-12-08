#!/bin/bash
# Roda dentro do flatpak-builder, com o OpenCPN do Flathub como runtime.
# O wxWidgets compartilhado desse app fica em /app; o .so precisa ligar nele.
set -euo pipefail

if [ -z "${LOP_TARGET:-}" ] || [ -z "${LOP_TARGET_VERSION:-}" ] || [ -z "${LOP_TARGET_ARCH:-}" ]; then
  echo "LOP_TARGET, LOP_TARGET_VERSION e LOP_TARGET_ARCH são obrigatórios." >&2
  exit 1
fi

export PATH="/app/bin:${PATH}"

wx_config=""
if command -v wx-config >/dev/null 2>&1; then
  wx_config="$(command -v wx-config)"
else
  wx_config="$(find /app /usr -name wx-config -type f 2>/dev/null | head -n 1 || true)"
fi
if [ -z "${wx_config}" ]; then
  echo "wx-config não está no runtime do OpenCPN." >&2
  find /app -name 'libwx*' -o -name 'wx-config' 2>/dev/null | head -n 40 >&2 || true
  exit 1
fi

echo "wx-config: ${wx_config}"
"${wx_config}" --version
"${wx_config}" --libs
echo "bibliotecas wx em /app:"
find /app -name 'libwx_gtk3u_core-3.2.so*' -o -name 'libwx_baseu-3.2.so*' 2>/dev/null | head -n 20 || true

cmake -S . -B build \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH=/app \
  -DwxWidgets_CONFIG_EXECUTABLE="${wx_config}" \
  -DLOP_BUILD_TESTS=OFF \
  -DLOP_TARGET="${LOP_TARGET}" \
  -DLOP_TARGET_VERSION="${LOP_TARGET_VERSION}" \
  -DLOP_TARGET_ARCH="${LOP_TARGET_ARCH}" \
  -DLOP_VERSION_SUFFIX="${LOP_VERSION_SUFFIX:-}" \
  -DLOP_FILE_SUFFIX="${LOP_FILE_SUFFIX:-}" \
  -DLOP_TARBALL_BASE_URL="${LOP_TARBALL_BASE_URL:-}"
cmake --build build --target lop_pi -j"$(nproc)"
strip --strip-unneeded build/liblop_pi.so
cmake --build build --target package_plugin -j"$(nproc)"
ls -l build/lop_pi-*.tar.gz
