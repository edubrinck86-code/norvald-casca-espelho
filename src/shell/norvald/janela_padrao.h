#pragma once

// Norvald OS (22/12/2026, ele: "os 3 botões do arquivos e da config estão diferentes, tem que padronizar tudo"):
// o corpo de toda janela da casca num lugar só: fundo, altura da barra e os três botões. Janela nova usa isto;
// nenhuma desenha os seus. Os outros apps recebem os mesmos botões do plugin norvald-decor, com as mesmas medidas.

#include "shell/norvald/norvald_estilo.h"

#include <functional>
#include <memory>
#include <string>

class Box;
class Button;
class Flex;
namespace ui {
  struct InputProps;
}

namespace norvald::janela {

  inline constexpr float kAlturaBarra = 44.0F;
  inline constexpr float kRespiroBarra = estilo::rBloco; // das laterais: o ✕ fica à mesma distância do canto em todas
  // metade da tela do Mac (1280 lógicos): com mínimo maior, encaixar de lado sobrava para fora
  inline constexpr float kLarguraMinima = 640.0F;
  inline constexpr float kRaio = estilo::raioFlutuante;

  // Vidro de janela com o fio neutro. Janela não leva aro de cobre (ele, 22/12): o cobre é das camadas por cima.
  void fundo(Box& caixa, float s);

  struct Acoes {
    std::string appId; // para o menu de encaixe achar a janela no Wayfire
    std::function<void()> minimizar;
    std::function<void()> maximizar;
    std::function<void()> fechar;
  };
  // Minimizar, maximizar e fechar, 30x26. Parar no maximizar abre o menu de encaixe.
  [[nodiscard]] std::unique_ptr<Flex> botoes(Acoes acoes, float s, Button** maximizar = nullptr);

  // A busca de toda janela: pílula de 30 com a lupa. Largura e o que ela filtra ficam com quem chama.
  [[nodiscard]] std::unique_ptr<Flex> busca(ui::InputProps campo, float s);

} // namespace norvald::janela
