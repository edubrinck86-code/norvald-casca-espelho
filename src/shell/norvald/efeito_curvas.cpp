#include "shell/norvald/efeito_curvas.h"

#include <algorithm>
#include <cmath>

namespace norvald::efeito {

  namespace {
    float eixo(float a, float b, float u) {
      const float v = 1.0F - u;
      return 3.0F * v * v * u * a + 3.0F * v * u * u * b + u * u * u;
    }
  } // namespace

  float bezier(float x1, float y1, float x2, float y2, float t) {
    t = std::clamp(t, 0.0F, 1.0F);
    float baixo = 0.0F;
    float alto = 1.0F;
    for (int i = 0; i < 24; ++i) {
      const float meio = 0.5F * (baixo + alto);
      (eixo(x1, x2, meio) < t ? baixo : alto) = meio;
    }
    return eixo(y1, y2, 0.5F * (baixo + alto));
  }

  float entradaForte(float t) { return bezier(0.22F, 1.0F, 0.36F, 1.0F, t); }

  float mola(float t) { return bezier(0.34F, 1.56F, 0.64F, 1.0F, t); }

  float molaDaIlha(float t, float zeta) {
    if (t <= 0.0F) {
      return 0.0F;
    }
    if (t >= 1.0F) {
      return 1.0F;
    }
    constexpr float w0 = 15.0F;
    const float s = t * kMolaIlhaMs / 1000.0F;
    const float raiz = std::sqrt(1.0F - zeta * zeta);
    const float wd = w0 * raiz;
    return 1.0F - std::exp(-zeta * w0 * s) * (std::cos(wd * s) + zeta / raiz * std::sin(wd * s));
  }

  float atrasoCascata(int indice) {
    return std::min(static_cast<float>(std::max(indice, 0)), kCascataMaxPassos) * kCascataPassoMs;
  }

  float progressoCascata(float ms, int indice) {
    return entradaForte((ms - atrasoCascata(indice)) / kCascataDuracaoMs);
  }

  float duracaoCascata(int blocos) { return atrasoCascata(std::max(blocos - 1, 0)) + kCascataDuracaoMs; }

  int valorContador(float ms, int alvo) {
    if (alvo <= 0) {
      return 0;
    }
    const float v = entradaForte(ms / kContadorMs) * static_cast<float>(alvo);
    return std::clamp(static_cast<int>(std::lround(v)), 0, alvo);
  }

} // namespace norvald::efeito
