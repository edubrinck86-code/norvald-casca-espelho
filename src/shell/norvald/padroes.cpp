#include "shell/norvald/padroes.h"

#include "shell/norvald/norvald_estilo.h"
#include "ui/builders.h"

#include <algorithm>

namespace norvald::padroes {

  namespace e = estilo;

  Color corDoTom(Tom t, float a) {
    switch (t) {
    case Tom::Atencao: return e::porModoCor(e::rgb(0xc9a24a, a), e::rgb(0x6b4e00, a));
    case Tom::Erro: return e::porModoCor(e::rgb(0x7a2830, a), e::rgb(0x7a2830, a));
    case Tom::Feito: return e::porModoCor(e::rgb(0x5f7a5a, a), e::rgb(0x2f5436, a));
    case Tom::Neutro: break;
    }
    return norvald::estilo::corDestaque(a); // neutro do medidor é o cobre (estado ativo)
  }

  Tom tomDaFracao(float f) {
    if (f < 0.2F) return Tom::Erro;
    if (f < 0.4F) return Tom::Atencao;
    return Tom::Neutro;
  }

  std::unique_ptr<Flex> ficha(const std::string& glifo, const std::string& titulo, const std::string& detalhe,
                              float s, Tom tom) {
    const ColorSpec corIcone =
        tom == Tom::Neutro ? e::tinta2() : fixedColorSpec(corDoTom(tom == Tom::Erro ? Tom::Atencao : tom));
    auto f = ui::row({.align = FlexAlign::Center, .gap = norvald::estilo::rBloco * s, .paddingV = norvald::estilo::rBloco * s, .paddingH = norvald::estilo::rBloco * s,
                      .fill = e::cartao(), .radius = 12 * s, .border = e::fioCartao(), .borderWidth = 1.0F});
    f->addChild(ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center,
                         .fill = e::fio(0.06F, 0.07F), .radius = 9 * s, .width = 32 * s,
                         .height = 32 * s},
                        ui::glyph({.glyph = glifo, .glyphSize = e::iBotao * s, .color = corIcone})));
    auto texto = ui::column({.align = FlexAlign::Start, .gap = 2 * s, .flexGrow = 1.0F});
    texto->addChild(ui::label({.text = titulo, .fontSize = e::tCorpo * s, .fontWeight = FontWeight::SemiBold,
                               .color = e::tinta(), .maxLines = 1}));
    if (!detalhe.empty()) {
      texto->addChild(ui::label({.text = detalhe, .fontSize = e::tLegenda * s, .color = e::tinta3(), .maxLines = 2}));
    }
    f->addChild(std::move(texto));
    return f;
  }

  std::unique_ptr<Flex> chaveValor(const std::vector<std::pair<std::string, std::string>>& linhas, float s,
                                   float largura) {
    auto col = ui::column({.align = FlexAlign::Stretch, .gap = 0.0F, .paddingV = norvald::estilo::rColado * s, .paddingH = norvald::estilo::rBloco * s,
                           .fill = e::cartao(), .radius = 12 * s, .border = e::fioCartao(), .borderWidth = 1.0F,
                           .width = largura > 0 ? largura : 0.0F});
    for (std::size_t i = 0; i < linhas.size(); ++i) {
      if (i > 0) col->addChild(ui::box({.fill = e::fio(0.06F, 0.07F), .height = 1.0F}));
      col->addChild(ui::row({.align = FlexAlign::Center, .justify = FlexJustify::SpaceBetween, .gap = norvald::estilo::rBloco * s,
                             .paddingV = norvald::estilo::rGrupo * s},
                            ui::label({.text = linhas[i].first, .fontSize = e::tCorpo * s, .color = e::tinta3(),
                                       .maxLines = 1}),
                            ui::label({.text = linhas[i].second, .fontSize = e::tCorpo * s, .color = e::tinta(),
                                       .maxLines = 1, .textAlign = TextAlign::End})));
    }
    return col;
  }

  std::unique_ptr<Node> medidor(float fracao, float largura, float s, Tom tom) {
    const float f = std::clamp(fracao, 0.0F, 1.0F);
    auto n = ui::node({.width = largura, .height = 6 * s});
    n->addChild(ui::box({.fill = e::fio(0.08F, 0.12F), .radius = 3 * s, .width = largura,
                         .height = 6 * s}));
    if (f > 0.0F) {
      n->addChild(ui::box({.fill = fixedColorSpec(corDoTom(tom, 0.9F)), .radius = 3 * s,
                           .width = std::max(6 * s, largura * f), .height = 6 * s}));
    }
    return n;
  }

  std::unique_ptr<Flex> miniPainel(const std::string& numero, const std::string& rotulo, float fracao, float largura,
                                   float s, Tom tom) {
    auto col = ui::column({.align = FlexAlign::Start, .gap = norvald::estilo::rGrupo * s, .paddingV = norvald::estilo::rBloco * s, .paddingH = norvald::estilo::rBloco * s,
                           .fill = e::cartao(), .radius = 12 * s, .border = e::fioCartao(), .borderWidth = 1.0F,
                           .width = largura});
    col->addChild(ui::label({.text = numero, .fontSize = e::tDisplay * s, .fontFamily = "Libre Caslon Text",
                             .color = e::tinta(), .maxLines = 1}));
    col->addChild(ui::label({.text = rotulo, .fontSize = e::tLegenda * s, .color = e::tinta3(), .maxLines = 1}));
    col->addChild(medidor(fracao, largura - 32 * s, s, tom));
    return col;
  }

  std::unique_ptr<Flex> aviso(Tom tom, const std::string& titulo, const std::string& oQueFazer, float s) {
    auto f = ui::row({.align = FlexAlign::Center, .gap = norvald::estilo::rBloco * s, .paddingV = norvald::estilo::rBloco * s, .paddingH = norvald::estilo::rBloco * s,
                      .fill = fixedColorSpec(corDoTom(tom, 0.16F)), .radius = 12 * s,
                      .border = fixedColorSpec(corDoTom(tom, 0.45F)), .borderWidth = 1.0F});
    const char* glifo = tom == Tom::Erro ? "alert-circle" : (tom == Tom::Feito ? "circle-check" : "info-circle");
    f->addChild(ui::glyph({.glyph = glifo, .glyphSize = e::iBotao * s,
                           .color = fixedColorSpec(corDoTom(tom == Tom::Erro ? Tom::Atencao : tom))}));
    auto texto = ui::column({.align = FlexAlign::Start, .gap = 2 * s, .flexGrow = 1.0F});
    texto->addChild(ui::label({.text = titulo, .fontSize = e::tCorpo * s, .fontWeight = FontWeight::SemiBold,
                               .color = e::tinta(), .maxLines = 2}));
    if (!oQueFazer.empty()) {
      texto->addChild(ui::label({.text = oQueFazer, .fontSize = e::tLegenda * s, .color = e::tinta2(), .maxLines = 3}));
    }
    f->addChild(std::move(texto));
    return f;
  }

} // namespace norvald::padroes
