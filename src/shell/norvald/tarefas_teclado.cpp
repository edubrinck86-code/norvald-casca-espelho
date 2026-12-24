// Teclado e ponteiro da janela das Tarefas. N nova, Enter abre, Espaço conclui, setas, Esc fecha.
#include "shell/norvald/tarefas_janela.h"

#include "core/input/key_modifiers.h"
#include "core/input/key_symbols.h"
#include "render/scene/input_area.h"
#include "ui/controls/input.h"
#include "wayland/wayland_connection.h"
#include "wayland/wayland_seat.h"

#include <linux/input-event-codes.h>

bool NorvaldTarefasJanela::onPointerEvent(const PointerEvent& event) {
  if (!aberta()) return false;
  const bool nesta = event.surface != nullptr && event.surface == m_surface->wlSurface();
  if (!nesta && !m_ponteiroDentro) return false;
  const auto x = static_cast<float>(event.sx);
  const auto y = static_cast<float>(event.sy);
  if (nesta && m_bordas.tratar(event, *m_surface, m_entrada, *m_wayland, escala())) {
    pintar();
    return true;
  }
  switch (event.type) {
  case PointerEvent::Type::Enter:
    m_ponteiroDentro = true;
    m_entrada.pointerEnter(x, y, event.serial);
    break;
  case PointerEvent::Type::Leave:
    m_ponteiroDentro = false;
    m_entrada.pointerLeave();
    break;
  case PointerEvent::Type::Motion:
    m_entrada.pointerMotion(x, y, m_wayland->lastInputSerial());
    break;
  case PointerEvent::Type::Button:
    m_entrada.pointerMotion(x, y, event.serial);
    // a barra de cima arrasta a janela onde não há botão
    if (event.pressed && event.button == BTN_LEFT && m_entrada.hoveredArea() == nullptr && y < 44.0F * escala()) {
      m_bordas.pegarBarra(event, *m_surface);
      return true;
    }
    m_entrada.pointerButton(x, y, event.button, event.pressed, event.serial, event.time, event.touch);
    break;
  case PointerEvent::Type::Axis:
    m_entrada.pointerAxis(x, y, event.axis, event.axisSource, event.axisValue, event.axisDiscrete,
                          event.axisValue120, event.axisLines);
    break;
  }
  pintar();
  return true;
}

void NorvaldTarefasJanela::onKeyboardEvent(const KeyboardEvent& event) {
  if (!aberta()) return;
  const bool ctrl = (event.modifiers & KeyMod::Ctrl) != 0;
  const bool alt = (event.modifiers & KeyMod::Alt) != 0;
  const InputArea* foco = m_entrada.focusedArea();
  const bool digitando = foco != nullptr && foco->capturesAllKeys();
  const auto sym = event.sym;

  // Esc sai do campo onde se está: fecha a composição, limpa a busca ou só solta o campo do detalhe
  if (event.pressed && digitando && KeySymbol::isEscape(sym)) {
    if (m_compor.aberta && m_campoNome != nullptr && m_detalheId.empty()) {
      fecharComposicao();
    } else if (m_novaLista) {
      m_entrada.setFocus(nullptr);
      m_novaLista = false;
      sujar(true, false, false);
    } else if (!m_busca.empty() && m_detalheId.empty()) {
      irPara(Vista::Hoje);
    } else {
      m_entrada.setFocus(nullptr);
    }
    return;
  }

  if (event.pressed && !digitando && !event.preedit) {
    bool tratou = true;
    if (KeySymbol::isEscape(sym)) {
      if (!m_detalheId.empty()) fecharDetalhe();
      else if (m_compor.aberta) fecharComposicao();
      else if (m_vista == Vista::Busca) irPara(Vista::Hoje);
      else {
        m_sel.clear();
        sujar(false, true, false);
      }
    } else if (!ctrl && !alt && (sym == XKB_KEY_n || sym == XKB_KEY_N || sym == XKB_KEY_q)) {
      abrirComposicao();
    } else if (KeySymbol::isEnter(sym)) {
      abrirDetalhe(m_sel);
    } else if (!ctrl && !alt && KeySymbol::isSpace(sym)) {
      concluir(m_sel);
    } else if (alt && KeySymbol::isUp(sym)) {
      reordenar(-1);
    } else if (alt && KeySymbol::isDown(sym)) {
      reordenar(1);
    } else if (KeySymbol::isDown(sym)) {
      selecionar(1);
    } else if (KeySymbol::isUp(sym)) {
      selecionar(-1);
    } else if (KeySymbol::isDelete(sym) || (ctrl && KeySymbol::isBackspace(sym))) {
      apagar(m_sel);
    } else if (ctrl && (sym == XKB_KEY_z || sym == XKB_KEY_Z)) {
      desfazer();
    } else if ((ctrl && (sym == XKB_KEY_f || sym == XKB_KEY_F)) || sym == XKB_KEY_slash) {
      m_focarBusca = true;
      sujar(false, false, false);
    } else if (ctrl && (sym == XKB_KEY_w || sym == XKB_KEY_W)) {
      fechar();
      return;
    } else {
      tratou = false;
    }
    if (tratou) return;
  }
  m_entrada.keyEvent(sym, event.utf32, event.modifiers, event.pressed, event.preedit);
  pintar();
}
