#pragma once

// Norvald OS (18/12/2026): Configurações › Telas. Lê o que o wlr-randr diz de cada monitor (o Wayfire fala
// wlr-output-management) e entrega listas prontas para a tela: resoluções, taxas, tamanho lógico. A casca só
// tem cliente somente-leitura do protocolo (output_management_globals), por isso a leitura vem do texto do wlr-randr.

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace norvald::telas {

  struct Modo {
    int largura = 0;
    int altura = 0;
    double hz = 0.0;
    bool atual = false;
    bool preferido = false;
  };

  struct Monitor {
    std::string nome;      // eDP-1, HDMI-A-2
    std::string descricao; // "Apple Computer Inc Color LCD"
    bool ativo = false;
    int x = 0;
    int y = 0;
    double escala = 1.0;
    int larguraMm = 0; // tamanho físico; 0 = o monitor não informa
    int alturaMm = 0;
    std::vector<Modo> modos; // sem repetidos (mesma resolução e taxa)

    // tela do próprio notebook: eDP, LVDS ou DSI
    [[nodiscard]] bool interno() const;
    [[nodiscard]] const Modo* modoAtual() const;
    // o nativo: o preferido do monitor; sem essa marca, a maior resolução
    [[nodiscard]] const Modo* modoPadrao() const;
    // tamanho no espaço do compositor: resolução dividida pela escala
    [[nodiscard]] int larguraLogica() const;
    [[nodiscard]] int alturaLogica() const;
  };

  [[nodiscard]] std::vector<Monitor> lerWlrRandr(std::string_view texto);

  // resoluções distintas, da maior para a menor
  [[nodiscard]] std::vector<std::pair<int, int>> resolucoes(const Monitor& m);
  // taxas da resolução, da maior para a menor
  [[nodiscard]] std::vector<double> taxas(const Monitor& m, int largura, int altura);
  // a maior taxa da resolução (padrão pedido: "a maior que o monitor oferece")
  [[nodiscard]] double maiorTaxa(const Monitor& m, int largura, int altura);

  [[nodiscard]] std::string rotuloResolucao(int largura, int altura); // "1920 × 1080"
  [[nodiscard]] std::string rotuloTaxa(double hz);                    // "60 Hz", "59,94 Hz"
  [[nodiscard]] std::string rotuloEscala(double escala);              // "100%", "125%"

  // tela do notebook densa (~192 ppp ou mais na resolução nativa) usa 200%; o resto, 100%
  [[nodiscard]] double escalaPadrao(const Monitor& m);

  // escalas oferecidas na tela
  [[nodiscard]] const std::vector<double>& escalasOferecidas();

} // namespace norvald::telas
