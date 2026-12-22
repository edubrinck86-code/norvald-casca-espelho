#include "shell/norvald/norvald_paletas.h"

#include "shell/norvald/norvald_estilo.h"
#include "ui/controls/flex.h"

namespace e = norvald::estilo;

namespace norvald::paletas {

  Button::ButtonPalette cartao() {
    Button::ButtonPalette p;
    p.borderWidth = 1.0F;
    p.normal = {.bg = e::cartao(), .border = e::fioCartao(), .label = e::tinta()};
    p.hover = {.bg = e::cartaoHover(), .border = e::fioCartao(), .label = e::tinta()};
    p.pressed = {.bg = e::cartao(), .border = e::fioCartao(), .label = e::tinta()};
    p.disabled = {.bg = e::cartao(), .border = e::linha(), .label = e::tinta3()};
    return p;
  }

  Button::ButtonPalette icone() {
    Button::ButtonPalette p;
    p.normal = {.bg = e::transparente(), .border = e::transparente(), .label = e::tinta2()};
    p.hover = {.bg = e::iconeHover(), .border = e::transparente(), .label = e::tinta()};
    p.pressed = {.bg = e::cartaoHover(), .border = e::transparente(), .label = e::tinta()};
    p.disabled = {.bg = e::transparente(), .border = e::transparente(), .label = e::tinta3()};
    return p;
  }

  // 22/12 (auditoria): regra do cobre — ele é a ação principal e o estado ativo, e mais nada. Principal = cobre
  // cheio com texto escuro; secundário = cartão (nível 1) com fio; o hover sobe um nível, o pressionado volta.
  Button::ButtonPalette botao(bool principal) {
    Button::ButtonPalette p;
    p.borderWidth = 1.0F;
    if (principal) {
      // normal segue o papel Primary; os tons de luz e sombra são calculados na montagem
      const ColorSpec luz = fixedColorSpec(e::corDestaqueClara(0.18F)); // 22/12: tons da cor do tema, não do cobre fixo
      ColorSpec borda = luz;
      borda.lightRole = ColorRole::Primary;
      p.normal = {.bg = e::cobre(), .border = borda, .label = e::sobreDestaque()};
      ColorSpec sombra = fixedColorSpec(e::corDestaqueEscura(0.12F));
      sombra.lightRole = ColorRole::Primary;
      p.hover = {.bg = borda, .border = e::cobreClaro(), .label = e::sobreDestaque()};
      p.pressed = {.bg = sombra, .border = borda, .label = e::sobreDestaque()};
    } else {
      p.normal = {.bg = e::cartao(), .border = e::fioCartao(), .label = e::tinta()};
      p.hover = {.bg = e::cartaoHover(), .border = e::fioCartao(), .label = e::tinta()};
      p.pressed = {.bg = e::cartao(), .border = e::fioCartao(), .label = e::tinta()};
    }
    p.disabled = {.bg = e::transparente(), .border = e::linha(), .label = e::tinta3()};
    return p;
  }

  Button::ButtonPalette navegacao() {
    Button::ButtonPalette p;
    p.normal = {.bg = e::transparente(), .border = e::transparente(), .label = e::tinta2()};
    p.hover = {.bg = e::navHover(), .border = e::transparente(), .label = e::tinta()};
    p.pressed = {.bg = e::cartaoHover(), .border = e::transparente(), .label = e::tinta()};
    p.disabled = {.bg = e::transparente(), .border = e::transparente(), .label = e::tinta3()};
    p.selected = Button::ButtonStateColors{.bg = e::destaque(0.18F), .border = e::transparente(), .label = e::tinta()};
    return p;
  }

  void cartaoAjustes(Flex& cartao, float escala) {
    cartao.setFill(e::transparente());
    cartao.setBorder(e::linha(), 1.0F);
    cartao.setRadius(e::raioCartaoAjustes * escala);
    cartao.setPadding(11.0F * escala, 12.0F * escala);
  }

} // namespace norvald::paletas
