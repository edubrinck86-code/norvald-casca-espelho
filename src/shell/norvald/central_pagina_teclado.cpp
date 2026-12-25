// Norvald OS (18/12/2026): Configurações › Teclado (obra N4). Só o que o botão-a-botão manda ENTRAR: layout, teclas
// de comando, ver atalhos e restaurar. Sem lista de layouts (o do sistema é o `norvald`, teclado Mac GB) e sem
// remapear teclas: Command e Option vêm do keyd, em /etc/keyd, que é do root, então a tela só informa.

#include "shell/norvald/central_panel.h"
#include "shell/norvald/central_estilo.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/norvald/teclado_ajustes.h"
#include "shell/norvald/wayfire_ini.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"
#include "ui/controls/button.h"
#include "ui/controls/flex.h"
#include "ui/controls/label.h"

#include <string>
#include <utility>

namespace e = norvald::estilo;

namespace {

  constexpr const char* kKeyd = "/etc/keyd/default.conf";

  void juntar(Flex& cartao, std::unique_ptr<Flex> l) {
    if (!cartao.children().empty()) {
      cartao.addChild(ui::separator({.color = norvald::central::linhaV4(), .thickness = 1.0F, .spacing = 0.0F}));
    }
    cartao.addChild(std::move(l));
  }

  // valor só de leitura, à direita da linha
  std::unique_ptr<Flex> pilula(const std::string& texto, float s) {
    return ui::row({.align = FlexAlign::Center, .paddingV = e::rColado * s, .paddingH = e::rGrupo * s, .fill = norvald::central::vela(0.04F), .radius = norvald::central::kRaioLinha * s, .border = norvald::central::linhaForteV4(), .borderWidth = 1.0F},
                   ui::label({.text = texto, .fontSize = e::tCorpo * s, .color = e::tinta2()}));
  }

} // namespace

void NorvaldCentralPanel::paginaTeclado(Flex& c) {
  const float s = contentScale();
  WayfireIni ini;
  const norvald::TecladoAjustes teclado(ini);

  c.addChild(titulo("Teclado", "Layout e teclas de comando"));

  // o aviso do "Restaurar" vale uma reconstrução só
  const std::string aviso = std::exchange(m_tecladoAviso, std::string{});

  auto k = cartao();
  {
    auto l = linha("Layout do teclado", "O teclado do Mac, com os acentos do português no Option");
    l->addChild(pilula(norvald::TecladoAjustes::nomeDoLayout(teclado.layoutAtual()), s));
    juntar(*k, std::move(l));
  }
  {
    auto l = linha("Command", norvald::TecladoAjustes::descricaoCommand(kKeyd));
    l->addChild(pilula("Fixo", s));
    juntar(*k, std::move(l));
  }
  {
    auto l = linha("Option", norvald::TecladoAjustes::descricaoOption(kKeyd));
    l->addChild(pilula("Fixo", s));
    juntar(*k, std::move(l));
  }
  {
    auto l = linha("Ver atalhos", "A lista de todos os atalhos do sistema");
    l->addChild(ui::button({.text = "Abrir", .fontSize = e::tLegenda * s, .customPalette = norvald::central::botao(false),
                            .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s, .radius = norvald::central::kRaioLinha * s,
                            .onClick = [this] { ir("shortcuts"); }}));
    juntar(*k, std::move(l));
  }
  {
    auto l = linha("Restaurar teclado", aviso.empty() ? "Volta o layout e a repetição das teclas ao padrão" : aviso);
    l->addChild(ui::button({.text = "Restaurar", .fontSize = e::tLegenda * s, .customPalette = norvald::central::botao(false),
                            .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s, .radius = norvald::central::kRaioLinha * s, .onClick = [this] {
                              papelDepois([this] {
                                WayfireIni w;
                                m_tecladoAviso = norvald::TecladoAjustes(w).restaurar()
                                                     ? "Teclado restaurado."
                                                     : "Não consegui gravar o wayfire.ini.";
                              });
                            }}));
    juntar(*k, std::move(l));
  }
  c.addChild(std::move(k));
}
