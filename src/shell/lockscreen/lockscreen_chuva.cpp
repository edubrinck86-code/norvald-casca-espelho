#include "shell/lockscreen/lockscreen_chuva.h"

#include <algorithm>
#include <cmath>

namespace lockscreen {

  namespace {
    constexpr float kGotasPorSegundo = 4.0F;
    constexpr float kRaioMin = 1.2F;
    constexpr float kRaioMax = 3.4F;
    constexpr float kVelMin = 40.0F;
    constexpr float kVelMax = 110.0F;
    constexpr float kRadFase = 1.2F;      // rad/s: o "anda e para" da gota
    constexpr float kDerivaPxPorSeg = 9.0F; // balanço lateral, como no protótipo (0,15 px/quadro)
    constexpr float kTauRastro = 1.2F;    // s: quanto o rastro demora a ser alcançado pela cauda
    constexpr float kDtMax = 0.1F;
    constexpr float kRastroMinimo = 1.0F; // abaixo disso a gota "caída" já não tem rastro e sai da lista
    constexpr float kPi = 3.14159265F;
  } // namespace

  ChuvaVidro::ChuvaVidro(std::uint32_t semente, int maxGotas)
      : m_max(std::clamp(maxGotas, 1, kMaxGotas)), m_estado(semente == 0 ? 1U : semente),
        m_semente(semente == 0 ? 1U : semente) {
    m_gotas.reserve(static_cast<std::size_t>(m_max));
  }

  float ChuvaVidro::sorteio01() {
    // xorshift32: determinístico, para o teste.
    m_estado ^= m_estado << 13;
    m_estado ^= m_estado >> 17;
    m_estado ^= m_estado << 5;
    return static_cast<float>(m_estado) / 4294967295.0F;
  }

  float ChuvaVidro::comprimentoRastro(const Gota& gota) noexcept { return std::max(0.0F, gota.y - gota.cauda); }

  void ChuvaVidro::reiniciar() {
    m_gotas.clear();
    m_acumuladorDeGeracao = 0.0F;
    m_estado = m_semente;
  }

  void ChuvaVidro::definirArea(float largura, float altura) {
    if (largura == m_largura && altura == m_altura) {
      return;
    }
    m_largura = std::max(0.0F, largura);
    m_altura = std::max(0.0F, altura);
    reiniciar();
  }

  void ChuvaVidro::gerar() {
    Gota gota;
    const float tamanho = sorteio01();
    gota.raio = kRaioMin + (kRaioMax - kRaioMin) * tamanho * tamanho; // poucas grandes, muitas pequenas
    gota.x = sorteio01() * m_largura;
    gota.y = -gota.raio * 2.0F;
    gota.cauda = gota.y;
    gota.velocidade = kVelMin + (kVelMax - kVelMin) * sorteio01();
    gota.fase = sorteio01() * 2.0F * kPi;
    m_gotas.push_back(gota);
  }

  void ChuvaVidro::avancar(float dtSeg) {
    if (m_largura <= 0.0F || m_altura <= 0.0F || dtSeg <= 0.0F) {
      return;
    }
    const float dt = std::min(dtSeg, kDtMax);

    m_acumuladorDeGeracao += kGotasPorSegundo * dt;
    while (m_acumuladorDeGeracao >= 1.0F) {
      m_acumuladorDeGeracao -= 1.0F;
      if (static_cast<int>(m_gotas.size()) < m_max) {
        gerar();
      }
    }

    const float seguir = 1.0F - std::exp(-dt / kTauRastro);
    for (Gota& gota : m_gotas) {
      if (!gota.caiu) {
        gota.fase += kRadFase * dt;
        gota.y += gota.velocidade * (0.5F + 0.5F * std::sin(gota.fase)) * dt;
        gota.x += std::sin(gota.fase * 3.0F) * kDerivaPxPorSeg * dt;
        if (gota.y - gota.raio > m_altura) {
          gota.caiu = true;
        }
      }
      gota.cauda += (gota.y - gota.cauda) * seguir;
    }

    std::erase_if(m_gotas, [](const Gota& gota) { return gota.caiu && comprimentoRastro(gota) < kRastroMinimo; });
  }

  void ChuvaVidro::preaquecer(float segundos) {
    constexpr float kPasso = 0.1F;
    for (float t = 0.0F; t < segundos; t += kPasso) {
      avancar(kPasso);
    }
  }

} // namespace lockscreen
