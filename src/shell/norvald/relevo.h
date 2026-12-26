#pragma once

// Norvald OS (25/12/2026): o relevo do que flutua (ilha e dock). A luz vem de cima à esquerda; tecla sobe, poço é cavado,
// apertar afunda. Cores do protótipo aprovado (docs/os/v4/RELEVO-ILHA-E-DOCK.md); a sombra é do desenho do fundo
// (RectRelief), sem desfoque ao vivo. Janelas e apps seguem no vidro de sempre: aqui é só para ilha, dock e aviso.

#include "render/core/render_styles.h"
#include "shell/norvald/nivel_do_aviso.h"
#include "ui/controls/button.h"

#include <functional>
#include <memory>

class Box;
class Flex;

namespace norvald::relevo {

  using Retoque = std::function<void(RoundedRectStyle&)>;

  // materiais
  [[nodiscard]] ColorSpec bandeja() noexcept; // o corpo da ilha e do dock
  [[nodiscard]] ColorSpec pedra() noexcept;   // cartão que sobe da bandeja
  [[nodiscard]] ColorSpec poco() noexcept;    // trilho, campo, lista cavada
  [[nodiscard]] ColorSpec tecla() noexcept;
  [[nodiscard]] ColorSpec teclaHover() noexcept;
  [[nodiscard]] Color luz() noexcept;
  [[nodiscard]] Color sombra() noexcept;

  // vermelho só no urgente, verde no WhatsApp, cobre no resto (ele, 25/12)
  [[nodiscard]] ColorSpec corDoAviso(TomDoAviso tom) noexcept;

  // retoques do fundo: mudam com o tema e com o estado
  [[nodiscard]] Retoque alto(float tamanho = 1.0F);
  [[nodiscard]] Retoque fundo(float tamanho = 1.0F);
  [[nodiscard]] Retoque juntar(Retoque a, Retoque b);
  // a cor do aviso mora na sombra dele: dá para identificar sem se destacar (ele, 25/12). Sem fio de cor em volta.
  [[nodiscard]] Retoque brilho(TomDoAviso tom, bool aceso, float alcance);

  // peças prontas
  // o corpo da ilha e do painel dela: bandeja, aro de cobre e o canto do painel
  [[nodiscard]] std::unique_ptr<Box> corpo(float raio);
  void pedra(Flex& f, float raio);
  void poco(Flex& f, float raio, float tamanho = 1.0F);
  void tecla(Button& b, bool principal = false, float tamanho = 1.0F);
  [[nodiscard]] Button::ButtonPalette paletaTecla(bool principal);

} // namespace norvald::relevo
