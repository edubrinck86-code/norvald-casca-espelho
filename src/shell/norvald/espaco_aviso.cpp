#include "shell/norvald/espaco_aviso.h"

#include <algorithm>
#include <cmath>

namespace norvald {

  void EspacoAviso::mostrar(std::string nome, std::uint32_t cor, std::int64_t agoraMs) {
    m_nome = std::move(nome);
    m_cor = cor;
    m_inicio = agoraMs;
  }

  bool EspacoAviso::visivel(std::int64_t agoraMs) const {
    return m_inicio >= 0 && agoraMs >= m_inicio && agoraMs < m_inicio + kDuracaoMs;
  }

  float EspacoAviso::opacidade(std::int64_t agoraMs) const {
    if (!visivel(agoraMs)) {
      return 0.0F;
    }
    const std::int64_t t = agoraMs - m_inicio;
    if (t < kEntradaMs) {
      const float x = static_cast<float>(t) / static_cast<float>(kEntradaMs);
      return 1.0F - std::pow(1.0F - x, 3.0F);
    }
    const std::int64_t resta = kDuracaoMs - t;
    if (resta < kSaidaMs) {
      return std::clamp(static_cast<float>(resta) / static_cast<float>(kSaidaMs), 0.0F, 1.0F);
    }
    return 1.0F;
  }

} // namespace norvald
