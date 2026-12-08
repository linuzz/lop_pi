#!/bin/bash
# Empacota o lop_pi contra o OpenCPN publicado no Flathub.
#
# O Plugin Manager compara <target-version> com a versão major da runtime.
# O app org.opencpn.OpenCPN no Flathub usa org.freedesktop.Platform 25.08
# (OpenCPN 5.14.2). Um tarball marcado 24.08, a runtime da época do
# OpenCPN 5.12, é recusado nessa instalação. O .so é compilado dentro
# desse app, para ligar no mesmo libwx_gtk3u_core-3.2.so.0 que ele carrega.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
RUNTIME_VERSION="25.08"
FLATPAK_BRANCH="stable"
TARGET="flatpak-x86_64"
ARCH="x86_64"
APP="org.opencpn.OpenCPN"

retry() {
  local attempt=1
  local delay=8
  while true; do
    if "$@"; then
      return 0
    fi
    if [ "${attempt}" -ge 5 ]; then
      echo "falhou após ${attempt} tentativas: $*" >&2
      return 1
    fi
    echo "tentativa ${attempt} falhou, nova em ${delay}s: $*" >&2
    sleep "${delay}"
    attempt=$((attempt + 1))
    delay=$((delay * 2))
  done
}

if ! command -v flatpak >/dev/null 2>&1 || ! command -v flatpak-builder >/dev/null 2>&1; then
  echo "flatpak e flatpak-builder precisam estar instalados." >&2
  exit 1
fi

# Instalação de sistema: a de usuário depende do barramento de sessão para
# o controle parental, e num runner sem esse barramento a instalação do app
# morre com "Could not connect: Connection refused".
retry sudo flatpak remote-add --if-not-exists flathub \
  https://dl.flathub.org/repo/flathub.flatpakrepo
retry sudo flatpak install -y --noninteractive flathub \
  "org.freedesktop.Platform//${RUNTIME_VERSION}" \
  "org.freedesktop.Sdk//${RUNTIME_VERSION}" \
  "${APP}"

runtime="$(flatpak info --show-runtime "${APP}")"
case "${runtime}" in
  */"${RUNTIME_VERSION}") ;;
  *)
    echo "O ${APP} do Flathub usa a runtime ${runtime}, não ${RUNTIME_VERSION}." >&2
    echo "Atualize RUNTIME_VERSION em ci/build-flatpak-tarball.sh para o valor que o app publica." >&2
    exit 1
    ;;
esac
echo "runtime do OpenCPN: ${runtime}"

stage="$(mktemp -d)"
trap 'rm -rf "${stage}"' EXIT
mkdir -p "${stage}/src"
tar -C "${ROOT}" \
  --exclude=./.git \
  --exclude=./.flatpak-builder \
  --exclude=./build \
  --exclude='./build-*' \
  --exclude='*.tar.gz' \
  -cf - . | tar -C "${stage}/src" -xf -

cat > "${stage}/manifest.yaml" <<EOF
id: org.opencpn.OpenCPN.Plugin.lop
runtime: ${APP}
runtime-version: ${FLATPAK_BRANCH}
sdk: org.freedesktop.Sdk//${RUNTIME_VERSION}
build-extension: true
separate-locales: false
appstream-compose: false
modules:
  - name: lop
    buildsystem: simple
    build-options:
      env:
        LOP_TARGET: ${TARGET}
        LOP_TARGET_VERSION: "${RUNTIME_VERSION}"
        LOP_TARGET_ARCH: ${ARCH}
        LOP_VERSION_SUFFIX: "${LOP_VERSION_SUFFIX:-}"
        LOP_FILE_SUFFIX: "${LOP_FILE_SUFFIX:-}"
        LOP_TARBALL_BASE_URL: "${LOP_TARBALL_BASE_URL:-}"
    build-commands:
      - bash ci/flatpak-build-inside.sh
    sources:
      - type: dir
        path: src
EOF

cd "${stage}"
flatpak-builder --disable-rofiles-fuse --force-clean --keep-build-dirs \
  --build-only --disable-updates \
  build-dir manifest.yaml

mapfile -t built < <(find "${stage}/.flatpak-builder" -type f -name "lop_pi-*_${TARGET}-${RUNTIME_VERSION}-${ARCH}.tar.gz")
if [ "${#built[@]}" -ne 1 ]; then
  echo "tarball Flatpak inesperado:" >&2
  printf '  %s\n' "${built[@]:-nenhum}" >&2
  exit 1
fi

mkdir -p "${ROOT}/build"
cp -f "${built[0]}" "${ROOT}/build/"
tarball="${ROOT}/build/$(basename "${built[0]}")"

tmpso="$(mktemp)"
member="$(tar -tzf "${tarball}" | grep '/lib/opencpn/liblop_pi.so$' | head -n 1)"
tar -xOf "${tarball}" "${member}" > "${tmpso}"
echo "dependências do .so Flatpak:"
readelf -d "${tmpso}"
size="$(stat -c%s "${tmpso}")"
deps="$(readelf -d "${tmpso}")"
rm -f "${tmpso}"
if [ "${size}" -gt 8000000 ]; then
  echo "liblop_pi.so tem ${size} bytes; o wx foi embutido em vez de ligado no do OpenCPN." >&2
  exit 1
fi
if ! grep -q 'libwx_gtk3u_core-3.2.so.0' <<<"${deps}"; then
  echo "o .so Flatpak não depende de libwx_gtk3u_core-3.2.so.0" >&2
  exit 1
fi
if ! grep -q 'libwx_baseu-3.2.so.0' <<<"${deps}"; then
  echo "o .so Flatpak não depende de libwx_baseu-3.2.so.0" >&2
  exit 1
fi
echo "tarball Flatpak: ${tarball}"
