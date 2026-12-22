// Norvald OS (18/12/2026): Configurações › Atalhos (obra N5). Busca e lista dos atalhos do sistema, lidos do
// wayfire.ini. Os que o botão-a-botão marca ENTRA e que o Wayfire deixa trocar mostram o gravador de teclas da casca
// (clicar e teclar a combinação); os outros ficam só de leitura. Desde 20/12 nenhum é editável: a tela mostra a
// tabela Mac (Cmd+Q, Ctrl+Cmd+←...) e avisa "ainda sem efeito" quando o wayfire.ini não tem a combinação.

#include "core/input/key_chord.h"
#include "shell/norvald/atalhos_catalogo.h"
#include "shell/norvald/central_panel.h"
#include "shell/norvald/central_estilo.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/norvald/tecla_wayfire.h"
#include "shell/norvald/wayfire_ini.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"
#include "ui/controls/flex.h"
#include "ui/controls/glyph.h"
#include "ui/controls/input.h"
#include "ui/controls/keybind_recorder.h"
#include "ui/controls/label.h"

#include <string>
#include <vector>

namespace e = norvald::estilo;

namespace {

  void juntar(Flex& cartao, std::unique_ptr<Flex> l) {
    if (!cartao.children().empty()) {
      cartao.addChild(ui::separator({.color = norvald::central::linhaV4(), .thickness = 1.0F, .spacing = 0.0F}));
    }
    cartao.addChild(std::move(l));
  }

} // namespace

// Monta os cartões por grupo. Refeita a cada letra da busca, só dentro da lista (o campo não perde o foco).
void NorvaldCentralPanel::atalhosPreencher(Flex& lista) {
  const float s = contentScale();
  WayfireIni ini;
  norvald::AtalhosCatalogo catalogo(ini);
  const auto linhas = norvald::AtalhosCatalogo::filtrar(catalogo.linhas(), m_atalhosBusca);

  if (linhas.empty()) {
    lista.addChild(ui::label({.text = "Nenhum atalho com esse nome.", .fontSize = e::tCorpo * s, .color = norvald::central::terciario()}));
    return;
  }
  if (!m_atalhosAviso.empty()) {
    lista.addChild(ui::label({.text = m_atalhosAviso, .fontSize = e::tCorpo * s, .color = e::ambar()}));
  }

  std::string grupoAtual;
  std::unique_ptr<Flex> k;
  for (const auto& l : linhas) {
    if (l.def->grupo != grupoAtual) {
      if (k != nullptr) {
        lista.addChild(std::move(k));
      }
      grupoAtual = l.def->grupo;
      lista.addChild(norvald::central::rotulo(grupoAtual, s));
      k = cartao();
    }
    auto row = linha(l.def->nome, "");
    if (l.def->editavel) {
      const std::string id = l.def->id;
      row->addChild(ui::keybindRecorder(
          {.chord = norvald::wayfire::acordeDeCombo(l.combo), .scale = s, .unsetPlaceholder = "Sem atalho",
           .recordingPlaceholder = "Tecle a combinação", .width = 170 * s,
           .onCommit = [this, id](KeyChord acorde) {
             // a página inteira é refeita: não pode acontecer dentro do evento do próprio gravador
             papelDepois([this, id, acorde] {
               WayfireIni w;
               norvald::AtalhosCatalogo cat(w);
               m_atalhosAviso = cat.trocar(id, acorde).aviso;
             });
           },
           .onReject = [this](KeybindRejection) {
             papelDepois([this] { m_atalhosAviso = "Essa combinação não serve. Use Ctrl, Alt, Super ou Shift com uma tecla."; });
           },
           .configure = [](KeybindRecorder& r) {
             r.setAllowSuper(true);
             r.setModifierPolicy(ModifierPolicy::Required);
           }}));
    } else {
      // 20/12/2026: mostra a tecla do Mac; o que o Wayfire recebe é assunto do keyd, não da pessoa
      if (!l.ativo) {
        row->addChild(ui::label({.text = "ainda sem efeito", .fontSize = e::tLegenda * s, .color = e::ambar()}));
      }
      row->addChild(ui::row({.align = FlexAlign::Center, .paddingV = e::rColado * s, .paddingH = e::rGrupo * s, .fill = norvald::central::vela(0.04F), .radius = norvald::central::kRaioLinha * s, .border = norvald::central::linhaForteV4(), .borderWidth = 1.0F},
                            ui::label({.text = norvald::AtalhosCatalogo::rotuloMac(*l.def), .fontSize = e::tCorpo * s,
                                       .color = e::tinta2()})));
    }
    juntar(*k, std::move(row));
  }
  if (k != nullptr) {
    lista.addChild(std::move(k));
  }
}

void NorvaldCentralPanel::paginaAtalhos(Flex& c) {
  const float s = contentScale();
  c.addChild(titulo("Atalhos", "Os atalhos do sistema no teclado do Mac (só leitura)"));

  c.addChild(ui::row(
      {.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = 2 * s, .paddingH = e::rBloco * s, .fill = norvald::central::vela(0.06F),
       .radius = 999.0F, .border = norvald::central::linhaV4(), .borderWidth = 1.0F},
      ui::glyph({.glyph = "search", .glyphSize = e::iTexto * s, .color = norvald::central::terciario()}),
      ui::input({.value = m_atalhosBusca, .placeholder = "Buscar atalho", .fontSize = e::tCorpo * s, .controlHeight = 30 * s,
                 .horizontalPadding = 0.0F, .clearButtonEnabled = false, .frameVisible = false, .flexGrow = 1.0F,
                 .onChange = [this](const std::string& texto) {
                   m_atalhosBusca = texto;
                   if (m_atalhosLista != nullptr) {
                     m_atalhosLista->clearChildren();
                     atalhosPreencher(*m_atalhosLista);
                     PanelManager::instance().refreshPanel("central");
                   }
                 }})));

  auto lista = ui::column({.out = &m_atalhosLista, .align = FlexAlign::Stretch, .gap = e::rGrupo * s});
  atalhosPreencher(*lista);
  // o aviso de uma troca vale uma reconstrução só
  m_atalhosAviso.clear();
  c.addChild(std::move(lista));
}
