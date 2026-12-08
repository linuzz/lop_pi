# Changelog

Formato [Keep a Changelog](https://keepachangelog.com/pt-BR/1.1.0/); versões
[SemVer](https://semver.org/lang/pt-BR/).

## [Unreleased]

## [0.1.2] - 2026-12-08

### Changed

- Resumo e descrição do plugin no catálogo em inglês, sem acentos que o
  Plugin Manager mostrava trocados.

### Fixed

- O OpenCPN não fecha mais ao atualizar o plugin: o painel é apagado na
  hora ao descarregar.
- Android: cada dígito digitado aparece na hora.

## [0.1.1] - 2026-12-08

### Changed

- Ícone **LOP** padrão da IMO MSC.1/Circ.1609 na barra, nas cores do
  NavTools; o botão fica marcado enquanto o painel está aberto.
- Proa, velocidade e corrente digitadas valem ao tocar Enter, ao sair do
  campo ou ao fechar o teclado, não a cada tecla; o primeiro toque num campo
  seleciona o texto.

### Fixed

- Painel no Android: redesenho forçado depois de cada toque, mudança e
  rolagem, e botões ▲ ▼ de rolagem, como no NavTools; a caixa **Sobrepor
  GPS** não fica mais desatualizada até reabrir o painel; linhas de estado
  quebradas na largura do painel.
- Lat e Lon mostram o ponto de partida da estimada.

## [0.1.0] - 2026-12-08

### Added

- Esqueleto do plugin `lop_pi` 0.1.0 a partir do NavTools: CMake, CI com os
  quatro alvos (Win32, Ubuntu, Flatpak, Android arm64), releases, catálogo de
  plugins próprio, ícone **LOP** na barra com a marca do NavTools.
- Navegação estimada a partir do GPS, de um ponto tocado na carta ou de
  coordenadas digitadas, com proa (agulha ou digitada), velocidade na
  superfície e corrente.
- **Sobrepor GPS** opcional: o próprio navio segue o plugin só enquanto
  marcado; a prioridade do GPS volta ao desmarcar, ao descarregar e depois
  de uma queda.
- Borda amarela e rótulo **GPS SOBREPOSTO** em toda carta enquanto ativo.
- Painel com **Partir do GPS**, **Marcar aqui** e campos de proa,
  velocidade e corrente; tradução pt_BR.
