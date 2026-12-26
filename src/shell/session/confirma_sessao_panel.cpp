#include "shell/session/confirma_sessao_panel.h"

#include "core/deferred_call.h"
#include "core/input/keybind_matcher.h"
#include "core/log.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/panel/panel_manager.h"
#include "shell/session/session_confirmacao.h"
#include "ui/builders.h"
#include "ui/controls/button.h"
#include "ui/controls/flex.h"

#include <memory>
#include <utility>

namespace {
  constexpr Logger kLog("session");
  namespace e = norvald::estilo;
} // namespace

void ConfirmaSessaoPanel::pedir(std::string acao, std::function<void()> aoConfirmar) {
  m_acao = std::move(acao);
  m_aoConfirmar = std::move(aoConfirmar);
  m_pendente = true;
  PanelManager::instance().openPanel("confirma-sessao", PanelOpenRequest{.context = m_acao});
}

float ConfirmaSessaoPanel::preferredWidth() const { return scaled(420.0F); }

float ConfirmaSessaoPanel::preferredHeight() const { return scaled(190.0F); }

void ConfirmaSessaoPanel::create() {
  m_pendente = false;
  const float s = contentScale();
  const auto texto = norvald::textoConfirmacao(m_acao);
  if (!texto.has_value()) {
    kLog.warn("confirma-sessao: aberta sem uma ação válida (\"{}\")", m_acao);
  }

  auto raiz = ui::column({.out = &m_raiz, .align = FlexAlign::Stretch, .gap = e::rBloco * s, .padding = e::rCartao * s});
  raiz->addChild(ui::row(
      {.align = FlexAlign::Center, .gap = e::rGrupo * s},
      ui::glyph({.glyph = texto ? texto->glyph : "shutdown", .glyphSize = 22 * s, .color = e::ambar()}),
      ui::label(
          {.text = texto ? texto->titulo : "Confirmar?", .fontSize = e::tTitulo * s, .fontFamily = std::string(e::fonteSerifa), .color = e::tinta(), .maxLines = 2,
           .flexGrow = 1.0F}
      )
  ));
  raiz->addChild(ui::label(
      {.text = texto ? texto->corpo : "", .fontSize = e::tCorpo * s, .color = e::tinta2(), .maxLines = 3}
  ));

  auto botoes = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s});
  // O Cancelar é o botão de destaque e o que vem em foco; o confirmar é de contorno.
  botoes->addChild(ui::button(
      {.out = &m_botaoCancelar, .text = "Cancelar", .fontSize = e::tCorpo * s,
       .customPalette = norvald::paletas::botao(true), .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s, .radius = 9 * s,
       .flexGrow = 1.0F, .onClick = [this] { cancelar(); }}
  ));
  botoes->addChild(ui::button(
      {.out = &m_botaoConfirmar, .text = texto ? texto->rotuloConfirmar : "Confirmar", .fontSize = e::tCorpo * s,
       .customPalette = norvald::paletas::botao(false), .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s, .radius = 9 * s,
       .flexGrow = 1.0F, .onClick = [this] { confirmar(); }}
  ));
  raiz->addChild(std::move(botoes));

  setRoot(std::move(raiz));
  if (m_animations != nullptr) {
    root()->setAnimationManager(m_animations);
  }
  m_foco = 0;
  pintarFoco();
}

void ConfirmaSessaoPanel::onOpen(std::string_view /*context*/) {
  m_foco = 0;
  pintarFoco();
}

void ConfirmaSessaoPanel::onClose() {
  m_raiz = nullptr;
  m_botaoCancelar = nullptr;
  m_botaoConfirmar = nullptr;
  if (!m_pendente) {
    m_aoConfirmar = nullptr; // fechou sem confirmar (Esc, clique fora): o pedido morre junto
  }
  clearReleasedRoot();
}

void ConfirmaSessaoPanel::doLayout(Renderer& renderer, float width, float height) {
  if (m_raiz == nullptr) {
    return;
  }
  m_raiz->setSize(width, height);
  m_raiz->layout(renderer);
  for (Button* b : {m_botaoCancelar, m_botaoConfirmar}) {
    if (b != nullptr) {
      b->updateInputArea();
    }
  }
}

void ConfirmaSessaoPanel::pintarFoco() {
  if (m_botaoCancelar != nullptr) {
    m_botaoCancelar->setKeyboardFocusHint(m_foco == 0);
  }
  if (m_botaoConfirmar != nullptr) {
    m_botaoConfirmar->setKeyboardFocusHint(m_foco == 1);
  }
  if (root() != nullptr) {
    root()->markPaintDirty();
  }
  PanelManager::instance().refresh();
}

void ConfirmaSessaoPanel::confirmar() {
  auto executar = std::move(m_aoConfirmar);
  m_aoConfirmar = nullptr;
  // Adiado: o clique está dentro do despacho de entrada do próprio painel que vai fechar.
  DeferredCall::callLater([executar = std::move(executar)] {
    PanelManager::instance().closePanel(/*animateClose=*/false);
    if (executar) {
      executar();
    }
  });
}

void ConfirmaSessaoPanel::cancelar() {
  m_aoConfirmar = nullptr;
  DeferredCall::callLater([] { PanelManager::instance().closePanel(/*animateClose=*/false); });
}

bool ConfirmaSessaoPanel::handleGlobalKey(
    std::uint32_t sym, std::uint32_t modifiers, bool pressed, bool preedit, bool repeat
) {
  if (!pressed || preedit || repeat) {
    return false;
  }
  if (KeybindMatcher::matches(KeybindAction::Cancel, sym, modifiers)) {
    cancelar();
    return true;
  }
  if (KeybindMatcher::matches(KeybindAction::Left, sym, modifiers)
      || KeybindMatcher::matches(KeybindAction::Right, sym, modifiers)
      || KeybindMatcher::matches(KeybindAction::TabNext, sym, modifiers)
      || KeybindMatcher::matches(KeybindAction::TabPrevious, sym, modifiers)) {
    m_foco = 1 - m_foco;
    pintarFoco();
    return true;
  }
  if (KeybindMatcher::matches(KeybindAction::Validate, sym, modifiers)) {
    if (m_foco == 1) {
      confirmar();
    } else {
      cancelar();
    }
    return true;
  }
  return false;
}
