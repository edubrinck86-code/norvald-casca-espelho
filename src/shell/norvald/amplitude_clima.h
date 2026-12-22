#pragma once

// Onde cai cada temperatura na escala da semana (barra mín–máx da ficha do clima). Só conta, para ter teste.

#include <algorithm>

namespace norvald {

  // 0 = mínima da semana, 1 = máxima; semana sem amplitude cai no meio
  inline float posicaoNaSemana(double t, double semanaMin, double semanaMax) noexcept {
    if (semanaMax <= semanaMin) return 0.5F;
    return static_cast<float>(std::clamp((t - semanaMin) / (semanaMax - semanaMin), 0.0, 1.0));
  }

  struct TrechoDaBarra {
    float inicio = 0.0F;
    float fim = 1.0F;
  };

  inline TrechoDaBarra trechoNaSemana(double min, double max, double semanaMin, double semanaMax) noexcept {
    if (semanaMax <= semanaMin) return {};
    return {posicaoNaSemana(min, semanaMin, semanaMax), posicaoNaSemana(max, semanaMin, semanaMax)};
  }

} // namespace norvald
