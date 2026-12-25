#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace lockscreen {

  // Uma gota no vidro do bloqueio. As medidas são em pixels lógicos da superfície.
  struct Gota {
    float x = 0.0F;
    float y = 0.0F;
    float raio = 0.0F;
    float velocidade = 0.0F; // pico em px/s; a gota para e anda conforme a fase
    float fase = 0.0F;
    float cauda = 0.0F; // ponta de trás do rastro; persegue a gota e por isso o rastro se apaga sozinho
    bool caiu = false;  // saiu pela borda de baixo; só o rastro ainda some
  };

  // Simulação da chuva do bloqueio (v4, "biblioteca na chuva"). Sem GL: o desenho fica no LockscreenChuvaNode.
  // Teto de 140 gotas (incluindo as que só deixam rastro), então o desenho nunca passa de 280 retângulos.
  class ChuvaVidro {
  public:
    static constexpr int kMaxGotas = 140;

    explicit ChuvaVidro(std::uint32_t semente = 0x9E3779B9U, int maxGotas = kMaxGotas);

    // Muda a área; se o tamanho mudou, recomeça (as posições antigas não valem mais).
    void definirArea(float largura, float altura);
    void reiniciar();
    // dt em segundos; dt grande (suspensão, tela parada) é cortado para não saltar a chuva inteira.
    void avancar(float dtSeg);
    // Enche o vidro de uma vez ao bloquear, para a chuva não começar do zero.
    void preaquecer(float segundos);

    [[nodiscard]] std::span<const Gota> gotas() const noexcept { return m_gotas; }
    [[nodiscard]] float largura() const noexcept { return m_largura; }
    [[nodiscard]] float altura() const noexcept { return m_altura; }
    [[nodiscard]] static float comprimentoRastro(const Gota& gota) noexcept;

  private:
    [[nodiscard]] float sorteio01();
    void gerar();

    int m_max;
    float m_largura = 0.0F;
    float m_altura = 0.0F;
    float m_acumuladorDeGeracao = 0.0F;
    std::uint32_t m_estado;
    std::uint32_t m_semente;
    std::vector<Gota> m_gotas;
  };

} // namespace lockscreen
