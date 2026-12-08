#pragma once

namespace lop {

// Canto do retângulo do rótulo em coordenadas de tela: origem no topo-esquerdo
// e Y crescendo para baixo, a mesma convenção do wxDC e do glOrtho do overlay.
enum class LabelScreenCorner { TopLeft, TopRight, BottomRight, BottomLeft };

struct LabelTexCoord {
    float s = 0.f;
    float t = 0.f;
};

// wxImage/wxBitmap guardam a primeira linha no topo dos glifos. glTexImage2D
// coloca essa primeira linha em t = 0. Com a projeção de tela (Y para baixo),
// o topo da caixinha amostra t = 0 e a base amostra t = 1. O eixo S não vira:
// esquerda = 0, direita = 1. Trocar o T devolve o texto de cabeça para baixo.
inline LabelTexCoord LabelTextureCoord(LabelScreenCorner corner) {
    switch (corner) {
        case LabelScreenCorner::TopLeft:
            return {0.f, 0.f};
        case LabelScreenCorner::TopRight:
            return {1.f, 0.f};
        case LabelScreenCorner::BottomRight:
            return {1.f, 1.f};
        case LabelScreenCorner::BottomLeft:
            return {0.f, 1.f};
        default:
            return {0.f, 0.f};
    }
}

}  // namespace lop
