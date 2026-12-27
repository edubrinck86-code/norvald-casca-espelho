#include "shell/norvald/botao_cobre.h"

#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"

namespace e = norvald::estilo;

namespace norvald::efeito {

  Button::ButtonPalette paletaBotao(bool principal, bool concluido) {
    if (!principal) {
      return norvald::paletas::botao(false);
    }
    Button::ButtonPalette p;
    p.borderWidth = 1.0F;
    // .btn.pri: tinta escura do protótipo (#24170f) sobre o cobre; .ok: verde-escuro com tinta clara
    const ColorSpec escura = e::sobreDestaque();
    if (concluido) {
      p.normal = {.bg = e::sucesso(), .border = e::sucesso(), .label = e::porModo(e::rgb(0xece3d3), e::rgb(0xfbf4e6))};
      p.hover = p.normal;
      p.pressed = p.normal;
    } else {
      p.normal = {.bg = e::cobre(), .border = e::cobre(), .label = escura};
      p.hover = {.bg = e::cobreClaro(), .border = e::cobreClaro(), .label = escura}; // o "enchimento" do hover
      p.pressed = {.bg = norvald::estilo::cobre(0.85F), .border = e::cobre(), .label = escura};
    }
    p.disabled = {.bg = e::transparente(), .border = e::linha(), .label = e::tinta3()};
    return p;
  }

} // namespace norvald::efeito
