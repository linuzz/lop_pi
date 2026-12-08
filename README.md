# LOP (`lop_pi`)

Plugin do [OpenCPN](https://opencpn.org) para pôr o próprio navio à mão:
navegação estimada a partir do GPS, de um ponto tocado na carta ou de
coordenadas digitadas, com proa, velocidade na superfície e corrente. As
linhas de posição (marcações, distâncias, alinhamentos) chegam nos próximos
ciclos.

O GPS real é sempre o padrão. O próprio navio só segue o plugin enquanto
**Sobrepor GPS** (**Override GPS**) está marcado, e uma borda amarela fica em
volta da carta enquanto isso.

Alvos: OpenCPN 5.12.4 Win32 oficial, Ubuntu 24.04, Flatpak (25.08) e
Android arm64 (OpenCPN 5.14). API de plugin 1.18. Mesma marca, CI e catálogo
do [NavTools](https://github.com/linuzz/rullercompass_pi).

## Download

Aba [Releases](https://github.com/linuzz/lop_pi/releases):

- `lop_pi.dll` e `lop_pi-*_msvc-wx32-10-x86.tar.gz` — Windows Win32
- `lop_pi-*_ubuntu-x86_64-24.04-x86_64.tar.gz` — Ubuntu 24.04
- `lop_pi-*_flatpak-x86_64-25.08-x86_64.tar.gz` — Flatpak
- `lop_pi-*_android-arm64-16-arm64.tar.gz` — Android arm64

`latest` leva o build da `main`; `pr-<N>`, os builds de um pull request
aberto; `catalog`, o catálogo de plugins.

## Instalar pelo catálogo de plugins

URL fixa do catálogo (a `main` e os PRs abertos, nos quatro alvos):

```
https://github.com/linuzz/lop_pi/releases/download/catalog/ocpn-plugins.xml
```

1. **Opções → Plugins → Configurações…**, caixa **Catálogo de plugins**.
2. Em **Selecionar catálogo de plugins**, escolha **custom**, cole a URL e
   toque em **Concluído**.
3. Toque em **Atualizar catálogo de plugins: custom**.
4. Escolha **LOP** e **Instalar** (ou **Atualizar**).

No Windows, **Configurações…** só abre com o modo especialista: acrescente
`CatalogExpert=1` abaixo de `[PlugIns]` em `C:\ProgramData\opencpn\opencpn.ini`
(OpenCPN fechado, editor como administrador). O catálogo personalizado
esconde os plugins oficiais; volte para **master** para vê-los. Detalhes e
casos do Android: README do NavTools, seção "Instalar pelo catálogo de
plugins" (o mesmo mecanismo).

## Compilar e testar

Linux:

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
cmake --build build --target package_plugin
```

Windows Win32 (prompt x86 do Visual Studio, wxWidgets 3.2.8 `vc14x_dll`):

```
cmake -S . -B build -G "Visual Studio 17 2022" -A Win32 -DwxWidgets_ROOT_DIR=%WXWIN% -DwxWidgets_LIB_DIR=%WXWIN%\lib\vc14x_dll
cmake --build build --config Release --target package_plugin
```

Android arm64: `bash ci/build-android-arm64.sh`. Flatpak:
`bash ci/build-flatpak-tarball.sh`. O CI (`.github/workflows/build.yml`)
roda os quatro e os testes em cada push e pull request.

Testes Python, sem compilar: `python -I tests/test_<nome>.py`.

## Estrutura

```
src/lop_pi.*         classe do plugin: barra, callbacks do OpenCPN
src/core/            código sem wx, testado por ctest
tests/               testes C++ (ctest) e Python
cmake/, ci/          empacotamento, checagens dos tarballs, catálogo
libs/opencpn-api/    ocpn_plugin.h e opencpn.lib Win32 da API 1.18 oficial
po/pt_BR.po          tradução (também instalada como pt)
FEATURES_MAP.md      funções protegidas (mapa); detalhe em FEATURES_LOG.md
```

## Licença

GPL-2.0-or-later, a mesma do OpenCPN. Veja `LICENSE`. O header
`libs/opencpn-api/ocpn_plugin.h` e o `opencpn.lib` vêm do projeto OpenCPN
([opencpn-libs](https://github.com/OpenCPN/opencpn-libs), `api-18`).
