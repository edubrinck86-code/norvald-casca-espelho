#include "shell/norvald/janela_padrao.h"

#include "shell/norvald/encaixe_menu.h"
#include "shell/norvald/norvald_paletas.h"
#include "ui/builders.h"

namespace e = norvald::estilo;

namespace norvald::janela {

  void fundo(Box& caixa, float s) {
    // por papel do tema, não cor pronta: trocar o tema repinta a janela aberta
    caixa.setFill(e::vidroJanela());
    caixa.setBorder(e::aro(), 1.0F); // 22/12 (ele): "pastas, apps e etc" com o mesmo aro das telas
    caixa.setRadius(kRaio * s);
  }

  namespace {
    std::unique_ptr<Button> botao(const char* glifo, float s, bool fecha, std::function<void()> acao) {
      auto p = paletas::icone();
      p.hover.bg = e::fio(0.10F, 0.09F);
      if (fecha) {
        // 22/12 (ele): vermelho vivo era destaque demais; vinho meio transparente, ícone na cor do papel
        p.hover.bg = e::porModo(e::rgb(0x7a2830, 0.55F), e::rgb(0x7a2830, 0.28F));
        p.hover.label = e::tinta();
        p.pressed = p.hover;
      }
      return ui::button({.glyph = std::string(glifo), .glyphSize = e::iTexto * s, .customPalette = p, .padding = 0.0F,
                         .radius = 7 * s, .width = 30 * s, .height = 26 * s, .onClick = std::move(acao)});
    }
  } // namespace

  std::unique_ptr<Flex> botoes(Acoes acoes, float s, Button** maximizar) {
    auto fila = ui::row({.align = FlexAlign::Center, .gap = e::rColado * s});
    fila->addChild(botao("minus", s, false, std::move(acoes.minimizar)));

    auto meio = botao("square", s, false, [acao = std::move(acoes.maximizar)] {
      EncaixeMenu::instance().fechar();
      if (acao) acao();
    });
    Button* no = meio.get();
    meio->setOnEnter([no, app = std::move(acoes.appId)] { EncaixeMenu::instance().pairou(app, *no); });
    meio->setOnLeave([] { EncaixeMenu::instance().saiuDoBotao(); });
    if (maximizar != nullptr) *maximizar = no;
    fila->addChild(std::move(meio));

    fila->addChild(botao("x", s, true, std::move(acoes.fechar)));
    return fila;
  }

  std::unique_ptr<Flex> busca(ui::InputProps campo, float s) {
    campo.fontSize = e::tCorpo * s;
    campo.controlHeight = 26 * s;
    campo.horizontalPadding = 0.0F;
    campo.clearButtonEnabled = false;
    campo.frameVisible = false;
    campo.flexGrow = 1.0F;
    return ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingH = e::rBloco * s,
                    .fill = e::fio(0.06F, 0.05F), .radius = 999.0F, .border = e::linha(), .borderWidth = 1.0F,
                    .height = 30 * s},
                   ui::glyph({.glyph = "search", .glyphSize = e::iTexto * s, .color = e::tinta3()}),
                   ui::input(std::move(campo)));
  }

} // namespace norvald::janela
