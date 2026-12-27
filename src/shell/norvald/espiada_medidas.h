#pragma once

// Norvald: as medidas da espiada, o que a ilha mostra quando o mouse para na hora (25/12/2026: um assunto por vez, abaixo
// da pílula, sem cobri-la). A superfície tem o tamanho do maior assunto; só o corpo muda, na mola.

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace norvald::espiada {

  enum class Assunto : std::uint8_t { Aviso, Tocando, Proximo };

  struct Tamanho {
    float largura = 0.0F;
    float altura = 0.0F;
  };

  inline constexpr Tamanho kPilula{300.0F, 40.0F}; // de onde o corpo nasce
  inline constexpr Tamanho kMaior{560.0F, 148.0F};
  inline constexpr float kSombra = 28.0F;      // sobra dos lados e embaixo para a sombra não ser cortada
  inline constexpr float kSombraTopo = 6.0F;
  inline constexpr float kRaio = 28.0F;
  inline constexpr float kMargem = 22.0F;
  inline constexpr float kTopo = 18.0F;
  inline constexpr float kPasso = 460.0F; // quanto um assunto anda ao dar lugar ao outro
  inline constexpr float kCapa = 88.0F;
  inline constexpr float kMolaMs = 620.0F;
  inline constexpr float kZeta = 0.74F; // quique Leve, escolhido por ele

  constexpr Tamanho tamanho(Assunto a, bool comAcoes = false) {
    switch (a) {
    case Assunto::Aviso: return {470.0F, comAcoes ? 148.0F : 104.0F};
    case Assunto::Tocando: return {560.0F, 144.0F};
    case Assunto::Proximo: break;
    }
    return {410.0F, 134.0F};
  }

  // a mola passa um pouco dos dois lados
  constexpr Tamanho entre(Tamanho a, Tamanho b, float t) {
    return {a.largura + (b.largura - a.largura) * t, a.altura + (b.altura - a.altura) * t};
  }

  // posição da mola em t (0..1 de kMolaMs); termina em 1 exato
  inline float mola(float t) {
    if (t <= 0.0F) {
      return 0.0F;
    }
    if (t >= 1.0F) {
      return 1.0F;
    }
    constexpr float w0 = 15.0F;
    const float s = t * kMolaMs / 1000.0F;
    const float raiz = std::sqrt(1.0F - kZeta * kZeta);
    const float wd = w0 * raiz;
    return 1.0F - std::exp(-kZeta * w0 * s) * (std::cos(wd * s) + kZeta / raiz * std::sin(wd * s));
  }

  // 26/12 (ele): passar a música também virava a página. Apertar o botão com o dedo na roda manda um passo de rolagem.
  inline constexpr int kRodaQuietaMs = 700;
  constexpr bool rodaVale(long long msDesdeOClique) { return msDesdeOClique < 0 || msDesdeOClique >= kRodaQuietaMs; }

  // 1 no lugar, 0 quando o assunto já saiu
  constexpr float opacidade(float distancia) {
    const float d = distancia < 0.0F ? -distancia : distancia;
    return std::clamp(1.0F - d * 1.15F, 0.0F, 1.0F);
  }

} // namespace norvald::espiada
