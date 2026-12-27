#include "shell/norvald/tarefas_pecas.h"

#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/norvald/tarefas_datas.h"
#include "ui/builders.h"

namespace e = norvald::estilo;

namespace norvald::tarefas::pecas {

  ColorSpec comAlfa(ColorSpec cor, float alfa) {
    cor.alpha *= alfa;
    return cor;
  }

  ColorSpec corPrioridade(int p) {
    switch (p) {
    case 1: return e::erro();
    case 2: return e::lareira();
    case 3: return colorSpecFromRole(ColorRole::Secondary);
    default: return e::tinta3();
    }
  }

  ColorSpec corData(const std::string& iso, const std::string& hoje) {
    const int n = diasEntre(hoje, iso);
    if (n < 0) return e::erro();
    if (n == 0) return e::cobre();
    if (n == 1) return e::lareira();
    return e::tinta2();
  }

  std::unique_ptr<Label> texto(std::string s, float tamanho, ColorSpec cor, int linhas, float grow) {
    return ui::label({.text = std::move(s), .fontSize = tamanho, .color = cor, .maxLines = linhas, .flexGrow = grow});
  }

  std::unique_ptr<Button> circulo(int prioridade, bool feita, float s, std::function<void()> acao) {
    const ColorSpec cor = corPrioridade(prioridade);
    Button::ButtonPalette p;
    p.borderWidth = 2.0F * s;
    p.normal = {.bg = comAlfa(cor, feita ? 1.0F : 0.12F), .border = cor,
                .label = feita ? e::sobreDestaque() : e::transparente()};
    p.hover = {.bg = comAlfa(cor, feita ? 1.0F : 0.28F), .border = cor,
               .label = feita ? e::sobreDestaque() : cor};
    p.pressed = p.hover;
    p.disabled = p.normal;
    return ui::button({.glyph = "check", .glyphSize = 11.0F * s, .customPalette = p, .padding = 0.0F,
                       .radius = 9.0F * s, .width = 18.0F * s, .height = 18.0F * s, .onClick = std::move(acao)});
  }

  std::unique_ptr<Button> chip(std::string rotulo, bool ligado, float s, std::function<void()> acao,
                               const char* glifo) {
    auto p = norvald::paletas::botao(false);
    if (ligado) {
      p.normal.border = e::cobre();
      p.normal.label = e::cobre();
      p.hover.border = e::cobre();
    }
    auto b = ui::button({.text = std::move(rotulo), .fontSize = e::tLegenda * s, .glyphSize = e::iTexto * s,
                         .customPalette = p, .paddingV = e::rColado * s, .paddingH = e::rGrupo * s,
                         .gap = e::rColado * s, .radius = 6.0F * s, .onClick = std::move(acao)});
    if (glifo != nullptr) {
      b->setGlyph(glifo);
    }
    return b;
  }

  std::unique_ptr<Button> linkCobre(std::string rotulo, float s, std::function<void()> acao) {
    auto p = norvald::paletas::icone();
    p.normal.label = e::cobre();
    p.hover.label = e::cobre();
    return ui::button({.text = std::move(rotulo), .fontSize = e::tLegenda * s, .customPalette = p,
                       .paddingV = 0.0F, .paddingH = e::rGrupo * s, .radius = 6.0F * s,
                       .height = e::alturaBotaoCompacto * s, .onClick = std::move(acao)});
  }

  std::unique_ptr<Button> iconeBotao(const char* glifo, float s, std::function<void()> acao, bool ativo) {
    return ui::button({.glyph = std::string(glifo), .glyphSize = e::iBotao * s, .enabled = ativo,
                       .customPalette = norvald::paletas::icone(), .padding = 0.0F, .radius = 8.0F * s,
                       .width = e::alturaBotaoCompacto * s, .height = e::alturaBotaoCompacto * s,
                       .onClick = std::move(acao)});
  }

  std::unique_ptr<Node> fio() {
    return ui::separator({.color = e::linha(), .thickness = 1.0F, .spacing = 0.0F});
  }

} // namespace norvald::tarefas::pecas
