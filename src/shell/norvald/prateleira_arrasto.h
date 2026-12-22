#pragma once

// Norvald OS (21/12/2026, UX v4): o que a prateleira faz quando alguém começa a arrastar um arquivo (#pr-acoes do
// protótipo). Lógica pura, sem Wayland nem painel: estado do arrasto, qual destino está sob o ponteiro (pela altura)
// e o que cada destino faz ao soltar. O painel desenha; o PrateleiraDnd (Wayland) avisa quando o arrasto chega,
// anda, sai ou solta.

#include <functional>
#include <string>
#include <vector>

namespace norvald {

  enum class DestinoArrasto { Nenhum, Motor, Converter, AbrirCom };

  class PrateleiraArrasto {
  public:
    // medidas do protótipo (régua e2/e3/e4), em px lógicos antes da escala
    static constexpr float kAlturaDestino = 40.0F;
    static constexpr float kGap = 8.0F;
    static constexpr float kFolgaBase = 20.0F; // rodapé do painel → destinos (o padding de 20 do painel v4)

    struct Resultado {
      bool feito = false;
      std::string aviso;
    };

    // altura total ocupada pelos três destinos (sem a folga da base)
    [[nodiscard]] static float alturaDestinos(float escala);
    // qual destino está sob y (coordenada dentro do painel; os destinos ficam colados no rodapé)
    [[nodiscard]] static DestinoArrasto destinoEm(float y, float alturaPainel, float escala);
    [[nodiscard]] static std::string rotulo(DestinoArrasto d);

    void comecar();
    void cancelar(); // soltou fora, Esc ou o compositor cancelou
    void sobre(DestinoArrasto d);
    [[nodiscard]] bool ativo() const noexcept { return m_ativo; }
    [[nodiscard]] DestinoArrasto atual() const noexcept { return m_sobre; }

    // soltou em d com estes arquivos. Fecha o arrasto. Destino Nenhum = soltou na área de guardar: guarda na lista.
    Resultado soltar(DestinoArrasto d, const std::vector<std::string>& caminhos);

    // "Abrir com…" usa o que a casca já tem de abrir arquivo (net::openFile); o painel liga isto
    std::function<bool(const std::string&)> abrir;

  private:
    // Mandar ao motor e Converter ainda não têm serviço do outro lado: o pedido fica anotado em
    // <estado>/noctalia/prateleira-pedidos.jsonl (uma linha por arquivo) e a pessoa é avisada disso.
    Resultado anotarPedido(DestinoArrasto d, const std::vector<std::string>& caminhos) const;

    bool m_ativo = false;
    DestinoArrasto m_sobre = DestinoArrasto::Nenhum;
  };

  // true enquanto o arrasto está sobre a prateleira (painel). A borda espera isto antes de recolher: o arrasto sai da
  // borda e só então entra no painel, e nesse meio-tempo nada pode fechar.
  bool& arrastoNoPainel();

} // namespace norvald
