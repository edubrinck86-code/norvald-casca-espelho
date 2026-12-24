#pragma once

// Norvald OS: peças que as partes da janela da Agenda repetem (posição absoluta na grade, cores da agenda).

#include "shell/norvald/agenda_cor.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "ui/builders.h"

#include <algorithm>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace norvald::agenda::pecas {

  namespace e = norvald::estilo;

  // a tinta sobre a cor da agenda (a escura do protótipo ou o creme, a que contrastar mais)
  inline Color tinta(Color fundo) noexcept { return tintaSobre(fundo, e::rgb(e::kCartaoClaro), e::rgb(0x16120e)); }

  // a cor da agenda, visível sobre o vidro do modo atual
  inline Color corDe(std::string_view hex) noexcept {
    return comContraste(corDaAgenda(hex, e::corDestaque()), e::corVidro(1.0F), 2.2);
  }

  inline Box* caixa(Node* pai, float x, float y, float l, float a, Color cor, float raio = 0.0F) {
    auto b = ui::box({.width = l, .height = a, .configure = [=](Box& c) {
                        c.setPosition(x, y);
                        c.setStyle(RoundedRectStyle{.fill = cor, .radius = Radii(raio)});
                      }});
    return static_cast<Box*>(pai->addChild(std::move(b)));
  }

  inline Box* linha(Node* pai, float x, float y, float l, float a) {
    return caixa(pai, x, y, l, a, e::fioCor(0.11F, 0.14F));
  }

  inline Label* texto(
      Node* pai, float x, float y, std::string t, float corpo, ColorSpec cor, float largura, int linhas = 1,
      FontWeight peso = FontWeight::Normal, TextAlign alinhar = TextAlign::Start
  ) {
    auto l = ui::label({.text = std::move(t), .fontSize = corpo, .fontWeight = peso, .color = cor,
                        .maxWidth = std::max(1.0F, largura), .maxLines = linhas, .textAlign = alinhar,
                        .configure = [=](Label& r) {
                          r.setPosition(x, y);
                          if (alinhar != TextAlign::Start) {
                            r.setMinWidth(std::max(1.0F, largura));
                          }
                        }});
    return static_cast<Label*>(pai->addChild(std::move(l)));
  }

  // .btn3: secundário em cartão; principal em cobre cheio
  inline std::unique_ptr<Button> botao(std::string t, float s, std::function<void()> acao, bool principal = false) {
    return ui::button({.text = std::move(t), .fontSize = e::tCorpo * s,
                       .customPalette = norvald::paletas::botao(principal), .paddingH = e::respiroBotaoCompacto * s,
                       .radius = e::raioBotao * s, .height = e::alturaBotaoCompacto * s,
                       .onClick = std::move(acao)});
  }

  inline std::unique_ptr<Button> icone(std::string_view glifo, float s, std::function<void()> acao,
                                       std::string dica = {}) {
    ui::ButtonProps p{.glyph = std::string(glifo), .glyphSize = e::iBotao * s,
                      .customPalette = norvald::paletas::icone(), .radius = 8 * s, .width = 28 * s, .height = 28 * s,
                      .onClick = std::move(acao)};
    if (!dica.empty()) {
      p.tooltip = std::move(dica);
    }
    return ui::button(std::move(p));
  }

} // namespace norvald::agenda::pecas
