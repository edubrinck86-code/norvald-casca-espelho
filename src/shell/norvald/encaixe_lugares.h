#pragma once

// Norvald OS (22/12/2026): a conta do menu de encaixe (o do ChromeOS ao parar no maximizar), sem tela nem Wayfire.

#include <cstdint>
#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <string>
#include <string_view>

namespace norvald::encaixe {

  enum class Lugar { Esquerda, Direita, CimaEsquerda, CimaDireita, BaixoEsquerda, BaixoDireita, Inteira };

  // Método do plugin grid do Wayfire: encaixa com a mesma animação dos atalhos.
  [[nodiscard]] std::string_view metodo(Lugar lugar) noexcept;

  struct Janela {
    std::int64_t id = -1;
    std::string saida; // nome do conector, como em WaylandOutput::connectorName
    int x = 0, y = 0;  // no canto da tela, em px lógicos
  };

  // Da resposta de "window-rules/list-views". Por app: entre várias, a que teve foco por último.
  [[nodiscard]] std::optional<Janela> porId(const nlohmann::json& janelas, std::int64_t id);
  [[nodiscard]] std::optional<Janela> porApp(const nlohmann::json& janelas, std::string_view appId);

  struct Ponto {
    int x = 0, y = 0;
  };
  // Canto do menu: centrado no botão, logo abaixo dele, sem sair da tela; sem espaço embaixo, vai para cima.
  [[nodiscard]] Ponto cantoDoMenu(int botaoCentroX, int botaoTopo, int botaoBase, int menuL, int menuA, int telaL,
                                  int telaA, int folga, int margem) noexcept;

} // namespace norvald::encaixe
