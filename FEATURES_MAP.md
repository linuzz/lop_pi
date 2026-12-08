# Mapa das funcionalidades pedidas pelo Linus

Este mapa lista, uma linha por item, o que continua em vigor em [`FEATURES_LOG.md`](FEATURES_LOG.md).

- Antes de qualquer alteração neste repositório, leia este mapa por inteiro e a [Regra](FEATURES_LOG.md#regra) do log. Ela vale para todo item listado aqui.
- Leia em `FEATURES_LOG.md` a entrada completa de cada item que a alteração toca.
- Quando um item entra, muda ou sai, atualize no mesmo pull request este mapa e a entrada de `FEATURES_LOG.md`.

Formato: item · onde fica (arquivo ou símbolo) · entrada no log.

## Em vigor

- Plugin `lop_pi` com o ícone **LOP** na barra, na marca do NavTools · `src/lop_pi.cpp`, `src/core/toolbar_icon.cpp` · [0.1.0, plugin](FEATURES_LOG.md#v010-plugin)
- Navegação estimada a partir da última posição, com proa (digitada ou da agulha), velocidade na superfície e corrente digitadas · `lop::DeadReckoner`, `lop::GroundTrack` em `src/core/dr.cpp`; `lop_pi::OnTick` · [0.1.0, estimada](FEATURES_LOG.md#v010-estimada)
- GPS real como padrão; **Sobrepor GPS** só enquanto marcado, com a prioridade do GPS devolvida ao desmarcar, ao descarregar e na partida seguinte a uma queda · `lop_pi::SetOverride`, `lop_pi::Feed`, `lop::PriorityOverride` (`src/priority_override.cpp`), `src/core/priority_maps.cpp` · [0.1.0, sobrepor](FEATURES_LOG.md#v010-sobrepor)
- Posição enviada marcada como estimada (RMC `E`, GGA 6) ou manual (RMC `M`, GGA 7) · `src/core/nmea_out.cpp` · [0.1.0, sobrepor](FEATURES_LOG.md#v010-sobrepor)
- Borda amarela e rótulo **GPS SOBREPOSTO** em toda carta enquanto **Sobrepor GPS** está marcado; somem ao desmarcar · `lop::DrawOverrideDC`, `lop::DrawOverrideGL` (`src/overlay_draw.cpp`), `src/core/override_border.h` · [0.1.0, borda](FEATURES_LOG.md#v010-borda)
- Poucos cliques: **Partir do GPS** e **Marcar aqui** (toque na carta) no painel · `src/lop_panel.cpp`, `lop_pi::MouseEventHook` · [0.1.0, poucos cliques](FEATURES_LOG.md#v010-cliques)
