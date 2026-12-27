#pragma once

// Norvald OS (21/12/2026, frente U3): o acabamento v4 da Central (v4/central.css + CENTRAL-NOTAS.md) num lugar só.
// Todas as páginas da Central tiram daqui para um ajuste valer nas 20 telas. Medidas da régua 4/8/12/16/20/24.

#include "shell/norvald/norvald_estilo.h"
#include "ui/builders.h"
#include "ui/controls/button.h"
#include "ui/controls/flex.h"
#include "ui/controls/label.h"

#include <memory>
#include <string>

namespace norvald::central {

  namespace e = norvald::estilo;

  // régua (--e1..--e6); trocar por e::e1..e6 quando a frente U1 publicar
  inline constexpr float kE1 = 4.0F, kE2 = 8.0F, kE3 = 12.0F, kE4 = 16.0F, kE5 = 20.0F, kE6 = 24.0F;
  inline constexpr float kRaioCartao = 14.0F; // --c-cartao
  inline constexpr float kRaioLinha = 10.0F;  // --c-lin e botões
  inline constexpr float kLarguraNav = 236.0F;
  inline constexpr const char* kSerifa = "Libre Caslon Text"; // trocar por e::fonteSerifa quando a U1 publicar

  // cobre do v4 (#c8834f) com alpha; não dependo do e::cobre() porque ele ainda é o antigo até a U1 entrar
  inline ColorSpec cobreA(float alpha = 1.0F) noexcept { return norvald::estilo::cobre(alpha); }
  inline ColorSpec tintaCobre() noexcept { return e::sobreDestaque(); } // texto sobre o cobre cheio
  // rgba(236,227,211,x): os fundos de cartão, linha solta e hover do v4
  inline ColorSpec vela(float alpha) noexcept { return e::porModo(e::rgb(0xece3d3, alpha), e::rgb(e::kLinhaClara, alpha)); }
  inline ColorSpec terciario() noexcept { return e::tinta3(); } // --c-t3
  inline ColorSpec linhaV4() noexcept { return e::linha(); }
  inline ColorSpec linhaForteV4() noexcept { return e::linhaForte(); }

  // .cartao: canto 14, fundo e::cartao() (22/12: era .035 e sumia ao lado dos outros), fio. O respiro vertical vem das linhas (12 em cima e embaixo de cada uma
  // + 4 aqui = os 16 do CSS até o texto); o horizontal é 16.
  inline std::unique_ptr<Flex> cartao(float s) {
    auto c = ui::column({.align = FlexAlign::Stretch});
    c->setFill(e::cartao());
    c->setBorder(e::fioCartao(), 1.0F);
    c->setRadius(kRaioCartao * s);
    c->setPadding(e::rGrupo * s, e::rCartao * s); // 22/12: régua (era 4/16)
    return c;
  }

  // .op e .prio: linha solta que vira cartão (padding 12/16, borda, canto 14)
  inline std::unique_ptr<Flex> linhaSolta(float s) {
    auto c = ui::row({.align = FlexAlign::Center, .gap = kE3 * s});
    c->setFill(e::cartao());
    c->setBorder(e::fioCartao(), 1.0F);
    c->setRadius(kRaioCartao * s);
    c->setPadding(e::rBloco * s, e::rCartao * s); // 22/12: régua (era 12/16)
    return c;
  }

  // .c-lin: texto 13.5 e sub-texto 12 em terciário; o controle entra depois, à direita
  inline std::unique_ptr<Flex> linha(const std::string& texto, const std::string& sub, float s) {
    auto col = ui::column(
        {.align = FlexAlign::Start, .gap = 2 * s, .flexGrow = 1.0F},
        ui::label({.text = texto, .fontSize = e::tCorpo * s, .color = e::tinta()})
    );
    if (!sub.empty()) {
      col->addChild(ui::label({.text = sub, .fontSize = e::tLegenda * s, .color = terciario()}));
    }
    // 22/12: linha de ajuste com 56 de altura mínima, como no ChromeOS (era só o respiro de 12)
    return ui::row({.align = FlexAlign::Center, .gap = e::rBloco * s, .paddingV = e::rGrupo * s, .paddingH = 0.0F,
                    .minHeight = e::alturaLinhaAjuste * s},
                   std::move(col));
  }

  // h2 em serifa 24 + .desc 13 em tinta2, 16 de respiro embaixo
  inline std::unique_ptr<Flex> titulo(const std::string& h2, const std::string& desc, float s) {
    auto t = ui::column(
        {.align = FlexAlign::Start, .gap = kE1 * s},
        ui::label({.text = h2, .fontSize = e::tDisplay * s, .fontWeight = FontWeight::Normal, .fontFamily = std::string(kSerifa),
                   .color = e::tinta()})
    );
    if (!desc.empty()) {
      t->addChild(ui::label({.text = desc, .fontSize = e::tCorpo * s, .color = e::tinta2(), .maxWidth = 520 * s}));
    }
    t->setPadding(0.0F, 0.0F, kE1 * s, 0.0F);
    return t;
  }

  // número de estatística (.stats b, .graf b): serifa 20
  inline std::unique_ptr<Label> numero(const std::string& texto, float s, ColorSpec cor = e::tinta()) {
    return ui::label({.text = texto, .fontSize = e::tTitulo * s, .fontWeight = FontWeight::Normal,
                      .fontFamily = std::string(kSerifa), .color = std::move(cor)});
  }

  // minúsculas -> MAIÚSCULAS para o .rot (ASCII e o bloco Latin-1 acentuado em UTF-8)
  inline std::string caixaAlta(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    for (std::size_t i = 0; i < in.size(); ++i) {
      const auto c = static_cast<unsigned char>(in[i]);
      if (c == 0xC3 && i + 1 < in.size()) {
        const auto d = static_cast<unsigned char>(in[i + 1]);
        out.push_back(static_cast<char>(c));
        out.push_back(static_cast<char>(d >= 0xA0 && d <= 0xBE && d != 0xB7 ? d - 0x20 : d));
        ++i;
      } else {
        out.push_back(static_cast<char>(c >= 'a' && c <= 'z' ? c - 32 : c));
      }
    }
    return out;
  }

  // .rot: rótulo de grupo, 11 px semibold, caixa-alta, terciário; 20 acima (8 + os 12 do espaçamento da página)
  inline std::unique_ptr<Flex> rotulo(const std::string& texto, float s) {
    auto r = ui::row({.align = FlexAlign::Center},
                     ui::label({.text = caixaAlta(texto), .fontSize = e::tLegenda * s, .fontWeight = FontWeight::Normal,
                                .color = terciario()}));
    r->setPadding(kE2 * s, 0.0F, 0.0F, 0.0F);
    return r;
  }

  // .btn / .btn.pri: contorno --linha-forte; principal em cobre cheio com tinta escura
  inline Button::ButtonPalette botao(bool principal) {
    Button::ButtonPalette p;
    p.borderWidth = 1.0F;
    if (principal) {
      p.normal = {.bg = cobreA(), .border = cobreA(), .label = tintaCobre()};
      p.hover = {.bg = e::cobreClaro(), .border = e::cobreClaro(), .label = tintaCobre()};
      p.pressed = {.bg = cobreA(0.85F), .border = cobreA(), .label = tintaCobre()};
    } else {
      p.normal = {.bg = e::transparente(), .border = linhaForteV4(), .label = e::tinta()};
      p.hover = {.bg = vela(0.09F), .border = vela(0.32F), .label = e::tinta()};
      p.pressed = {.bg = vela(0.12F), .border = vela(0.32F), .label = e::tinta()};
    }
    p.disabled = {.bg = e::transparente(), .border = linhaV4(), .label = terciario()};
    return p;
  }

  // .cn: pílula; hover .06; ativa em cobre .22 com borda cobre (o fio de luz do topo o toolkit não desenha)
  inline Button::ButtonPalette navegacao() {
    Button::ButtonPalette p;
    p.borderWidth = 1.0F;
    p.normal = {.bg = e::transparente(), .border = e::transparente(), .label = e::tinta2()};
    p.hover = {.bg = vela(0.06F), .border = e::transparente(), .label = e::tinta()};
    p.pressed = {.bg = vela(0.09F), .border = e::transparente(), .label = e::tinta()};
    p.disabled = {.bg = e::transparente(), .border = e::transparente(), .label = terciario()};
    p.selected = Button::ButtonStateColors{.bg = cobreA(0.22F), .border = cobreA(0.30F), .label = e::tinta()};
    return p;
  }

} // namespace norvald::central
