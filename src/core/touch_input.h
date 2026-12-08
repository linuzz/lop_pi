#pragma once

#include <cstdint>

namespace lop {

// Android (OpenCPN 5.14, wxQt 3.1.0): um toque no painel chega como dois ou
// mais cliques em menos de meio segundo (log do SM-S938B: a mesma caixa de
// marcar mudou quatro vezes em 0,54 s). Uma caixa marcava e desmarcava, e
// um botão de liga/desliga voltava ao estado anterior. Este guarda deixa
// passar só o primeiro clique de cada controle numa sequência rápida.
struct RepeatGuard {
    std::uintptr_t last_control = 0;
    long long last_ms = -1;
};

// 350 ms: as repetições de uma rajada vêm a 140-340 ms uma da outra; dois
// toques de propósito no mesmo botão vieram a 420 ms (log da 1.0.16).
constexpr long long kTouchRepeatWindowMs = 350;

// true: é repetição do mesmo controle e deve ser descartada. A janela anda
// com cada repetição, para uma rajada inteira contar como um toque.
inline bool IsRepeatedTap(RepeatGuard& guard, std::uintptr_t control, long long now_ms,
                          long long window_ms = kTouchRepeatWindowMs) {
    const long long elapsed = now_ms - guard.last_ms;
    const bool repeat = guard.last_ms >= 0 && control != 0 && control == guard.last_control && elapsed >= 0 &&
                        elapsed < window_ms;
    guard.last_control = control;
    guard.last_ms = now_ms;
    return repeat;
}

}  // namespace lop
