#pragma once

// O arrasto sobre a prateleira. Lógica pura, sem Wayland nem painel: estado, destino sob o ponteiro (pela altura) e o que
// acontece ao soltar. 26/12/2026: os destinos são os que fazem alguma coisa (antes, "motor" e "converter" iam para uma
// fila que ninguém lia).

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace norvald {

  enum class DestinoArrasto : std::uint8_t { Nenhum, Secretaria, Email, Pdf, GuardarEm };
  inline constexpr std::array kDestinos{DestinoArrasto::Secretaria, DestinoArrasto::Email, DestinoArrasto::Pdf,
                                        DestinoArrasto::GuardarEm};

  class PrateleiraArrasto {
  public:
    static constexpr float kTopo = 56.0F; // o título "Solte em cima"; soltar ali guarda
    static constexpr float kGap = 12.0F;
    static constexpr float kBase = 20.0F;

    struct Resultado {
      bool feito = false;
      std::string aviso;
    };

    // os quatro dividem a altura que sobra; é a mesma conta que desenha e que acha o destino
    [[nodiscard]] static float alturaDestino(float alturaPainel, float escala);
    [[nodiscard]] static DestinoArrasto destinoEm(float y, float alturaPainel, float escala);
    [[nodiscard]] static std::string rotulo(DestinoArrasto d);
    [[nodiscard]] static const char* glifo(DestinoArrasto d);

    void comecar();
    void cancelar(); // soltou fora, Esc ou o compositor cancelou
    void sobre(DestinoArrasto d);
    [[nodiscard]] bool ativo() const noexcept { return m_ativo; }
    [[nodiscard]] DestinoArrasto atual() const noexcept { return m_sobre; }

    // soltou em d com estes arquivos. Fecha o arrasto. Destino Nenhum = guarda na lista.
    Resultado soltar(DestinoArrasto d, const std::vector<std::string>& caminhos);

    // quem faz o serviço (o painel liga)
    std::function<Resultado(DestinoArrasto, const std::vector<std::string>&)> fazer;

  private:
    bool m_ativo = false;
    DestinoArrasto m_sobre = DestinoArrasto::Nenhum;
  };

  // true enquanto o arrasto está sobre a prateleira (painel). A borda espera isto antes de recolher: o arrasto sai da
  // borda e só então entra no painel, e nesse meio-tempo nada pode fechar.
  bool& arrastoNoPainel();

} // namespace norvald
