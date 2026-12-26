#pragma once

// 25/12/2026 (Eduardo escolheu "uma por vez"): medidas da ilha espiada. Cada assunto tem o seu tamanho e a ilha cresce o
// que ele pede; a superfície tem o tamanho do maior e só o corpo muda.

#include <algorithm>
#include <cstdint>

namespace norvald::ilha {

  enum class Pagina : std::uint8_t { Secretaria, Aviso, Tocando, Proximo, Foco };

  // 26/12: as páginas ficam sempre na mesma ordem; o que muda é em qual a ilha abre
  constexpr int vezDeAbrir(Pagina p, bool elaChama) {
    switch (p) {
    case Pagina::Aviso: return 0;
    case Pagina::Secretaria: return elaChama ? 1 : 5;
    case Pagina::Tocando: return 2;
    case Pagina::Proximo: return 3;
    case Pagina::Foco: break;
    }
    return 4;
  }

  struct Tamanho {
    float largura = 0.0F;
    float altura = 0.0F;
  };

  inline constexpr float kAlturaPilula = 32.0F; // a da barra
  inline constexpr float kFolgaLeito = 3.0F;    // da beira da pílula até a peça que sobe
  inline constexpr float kTeclaIcone = 24.0F;
  inline constexpr float kLarguraPilula = 300.0F; // medida ao vivo, com os ícones; é de onde os painéis nascem
  inline constexpr float kTopoPagina = 20.0F;     // 25/12 (ele): abre abaixo da pílula, sem cobri-la; a hora não se repete
  inline constexpr float kMargem = 22.0F;
  inline constexpr float kPassoPagina = 460.0F; // quanto uma página anda ao dar lugar à outra
  inline constexpr float kCapa = 88.0F;

  constexpr Tamanho tamanhoDaPagina(Pagina p, bool comAcoes = false) {
    switch (p) {
    case Pagina::Secretaria: return {470.0F, 148.0F};
    case Pagina::Aviso: return {470.0F, comAcoes ? 148.0F : 102.0F};
    case Pagina::Tocando: return {560.0F, 144.0F};
    case Pagina::Proximo: return {410.0F, 134.0F};
    case Pagina::Foco: break;
    }
    return {410.0F, 134.0F};
  }

  inline constexpr Tamanho kMaior{560.0F, 148.0F};

  // entre duas páginas o tamanho também fica entre as duas; a mola passa um pouco dos dois lados
  constexpr Tamanho entre(Tamanho a, Tamanho b, float t) {
    return {a.largura + (b.largura - a.largura) * t, a.altura + (b.altura - a.altura) * t};
  }

  // 26/12 (ele): passar a música também virava a página. Apertar o botão com o dedo na roda manda um passo de rolagem
  inline constexpr int kRodaQuietaMs = 700;
  constexpr bool rodaVale(long long msDesdeOClique) { return msDesdeOClique < 0 || msDesdeOClique >= kRodaQuietaMs; }

  // 1 no lugar, 0 quando a página já saiu
  constexpr float opacidadeDaPagina(float distancia) {
    const float d = distancia < 0.0F ? -distancia : distancia;
    return std::clamp(1.0F - d * 1.15F, 0.0F, 1.0F);
  }

} // namespace norvald::ilha
