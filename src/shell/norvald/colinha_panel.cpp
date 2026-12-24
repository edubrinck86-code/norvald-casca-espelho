#include "shell/norvald/colinha_panel.h"

#include "core/deferred_call.h"
#include "shell/norvald/atalhos_catalogo.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"
#include "render/scene/input_area.h"
#include "ui/controls/label.h"

#include <xkbcommon/xkbcommon-keysyms.h>

#include <algorithm>
#include <string>
#include <vector>

namespace e = norvald::estilo;

namespace {

  constexpr int kColunas = 3;
  constexpr float kLarguraColuna = 300.0F;
  constexpr float kVaoColunas = 40.0F;
  constexpr float kVaoLinhas = 9.0F;

  struct Grupo {
    std::string nome;
    std::vector<const norvald::Atalho*> itens;
  };

  // 22/12: o catálogo guarda a captura em "Sistema"; na colinha ela ganha grupo próprio, como no CheatSheet.
  // Teclas de mídia (volume, brilho) ficam de fora: o teclado já as desenha e só gastariam linhas.
  std::vector<Grupo> grupos() {
    std::vector<Grupo> r;
    for (const auto& a : norvald::AtalhosCatalogo::todos()) {
      const std::string id = a.id;
      if (a.mac[0] == '\0' || id.starts_with("vol_") || id.starts_with("luz_") || id == "mudo") {
        continue;
      }
      const std::string nome = id.starts_with("captura_") ? "Captura" : a.grupo;
      auto it = std::ranges::find_if(r, [&](const Grupo& g) { return g.nome == nome; });
      if (it == r.end()) {
        r.push_back({.nome = nome, .itens = {}});
        it = r.end() - 1;
      }
      it->itens.push_back(&a);
    }
    return r;
  }

  std::vector<std::string> teclas(std::string_view mac) {
    std::vector<std::string> r;
    std::string atual;
    for (const char c : mac) {
      if (c == '+' && !atual.empty()) {
        r.push_back(atual);
        atual.clear();
      } else {
        atual += c;
      }
    }
    if (!atual.empty()) {
      r.push_back(atual);
    }
    return r;
  }

  // só modificadores soltos não fecham (o Cmd ainda está apertado quando o cartão abre)
  bool ehModificador(std::uint32_t sym) { return sym >= XKB_KEY_Shift_L && sym <= XKB_KEY_Hyper_R; }

} // namespace

NorvaldColinhaPanel::NorvaldColinhaPanel(ControlCenterServices services) : m_svc(services) {}

NorvaldColinhaPanel::~NorvaldColinhaPanel() = default;

void NorvaldColinhaPanel::fechar() {
  DeferredCall::callLater([] { PanelManager::instance().closePanelById("colinha"); });
}

bool NorvaldColinhaPanel::handleGlobalKey(
    std::uint32_t sym, std::uint32_t /*modifiers*/, bool pressed, bool preedit, bool repeat
) {
  if (!pressed || preedit || repeat || ehModificador(sym)) {
    return false;
  }
  fechar();
  return true;
}

void NorvaldColinhaPanel::create() {
  const float s = contentScale();
  auto raiz = ui::column({.out = &m_raiz, .align = FlexAlign::Center, .justify = FlexJustify::Center, .gap = 0.0F});

  // clicar fora do cartão fecha
  raiz->addChild(ui::inputArea({.x = 0.0F, .y = 0.0F, .participatesInLayout = false,
                                .onClick = [this](const InputArea::PointerData&) { fechar(); }}));

  const auto todos = grupos();
  // reparte os grupos em colunas pelo total de linhas (guloso: o próximo grupo vai para a coluna mais curta)
  std::vector<std::vector<const Grupo*>> colunas(kColunas);
  std::vector<std::size_t> alturas(kColunas, 0);
  for (const auto& g : todos) {
    const auto menor = std::ranges::min_element(alturas) - alturas.begin();
    colunas[static_cast<std::size_t>(menor)].push_back(&g);
    alturas[static_cast<std::size_t>(menor)] += g.itens.size() + 2;
  }

  auto linhaColunas = ui::row({.align = FlexAlign::Start, .gap = kVaoColunas * s});
  for (const auto& col : colunas) {
    if (col.empty()) {
      continue;
    }
    auto coluna = ui::column({.align = FlexAlign::Stretch, .gap = kVaoLinhas * s, .width = kLarguraColuna * s});
    for (const Grupo* g : col) {
      coluna->addChild(ui::label({.text = g->nome, .fontSize = e::tLegenda * s, .color = e::cobreClaro()}));
      for (const auto* a : g->itens) {
        auto caixas = ui::row({.align = FlexAlign::Center, .gap = e::rColado * s});
        for (const auto& t : teclas(a->mac)) {
          caixas->addChild(ui::row({.align = FlexAlign::Center, .paddingV = 2 * s, .paddingH = e::rGrupo * s,
                                    .radius = 5 * s, .border = e::fio(0.18F, 0.24F),
                                    .borderWidth = 1.0F},
                                   ui::label({.text = t, .fontSize = e::tLegenda * s, .color = e::tinta2()})));
        }
        coluna->addChild(ui::row({.align = FlexAlign::Center, .justify = FlexJustify::SpaceBetween},
                                 ui::label({.text = a->nome, .fontSize = e::tCorpo * s, .color = e::tinta(),
                                            .maxWidth = 150 * s, .maxLines = 2, .flexGrow = 1.0F}),
                                 std::move(caixas)));
      }
      coluna->addChild(ui::row({.height = 8 * s}));
    }
    linhaColunas->addChild(std::move(coluna));
  }

  // vidro único (e::vidro, desfocado pelo Wayfire), raio 22, aro de cobre a .55 (pedido dele, 22/12)
  raiz->addChild(ui::column(
      {.align = FlexAlign::Start, .gap = e::rCartao * s, .paddingV = e::rCartao * s, .paddingH = e::rCartao * s,
       .fill = e::vidro(), .radius = e::raioPainel * s,
       .border = e::aro(), .borderWidth = 1.0F},
      ui::label({.text = "Atalhos", .fontSize = e::tTitulo * s, .fontFamily = std::string(e::fonteSerifa),
                 .color = e::tinta()}),
      std::move(linhaColunas)));
  setRoot(std::move(raiz));
}

void NorvaldColinhaPanel::onClose() {
  m_raiz = nullptr;
  clearReleasedRoot();
}

void NorvaldColinhaPanel::doLayout(Renderer& renderer, float width, float height) {
  if (m_raiz == nullptr) {
    return;
  }
  m_raiz->setSize(width, height);
  m_raiz->layout(renderer);
  // a área de clique de fora cobre a tela toda; o cartão fica por cima dela
  if (!m_raiz->children().empty()) {
    if (auto* fundo = dynamic_cast<InputArea*>(m_raiz->children().front().get()); fundo != nullptr) {
      fundo->setFrameSize(width, height);
    }
  }
}
