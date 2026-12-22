#include "shell/norvald/janela_bordas.h"

#include "cursor-shape-v1-client-protocol.h"
#include "render/scene/input_dispatcher.h"
#include "wayland/toplevel_surface.h"
#include "wayland/wayland_connection.h"

#include <cmath>
#include <linux/input-event-codes.h>

namespace norvald {

  namespace {
    constexpr std::uint32_t kCima = 1, kBaixo = 2, kEsquerda = 4, kDireita = 8;
  }

  std::uint32_t BordasDaJanela::bordaEm(float x, float y, float largura, float altura, float faixa,
                                        float canto) noexcept {
    if (x < 0.0F || y < 0.0F || x >= largura || y >= altura) {
      return 0;
    }
    const std::uint32_t h = x < canto ? kEsquerda : (x >= largura - canto ? kDireita : 0U);
    const std::uint32_t v = y < canto ? kCima : (y >= altura - canto ? kBaixo : 0U);
    if (h != 0 && v != 0) {
      return h | v;
    }
    if (x < faixa) return kEsquerda;
    if (x >= largura - faixa) return kDireita;
    if (y < faixa) return kCima;
    if (y >= altura - faixa) return kBaixo;
    return 0;
  }

  std::uint32_t BordasDaJanela::cursorDa(std::uint32_t borda) noexcept {
    switch (borda) {
    case kCima: return WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_N_RESIZE;
    case kBaixo: return WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_S_RESIZE;
    case kEsquerda: return WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_W_RESIZE;
    case kDireita: return WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_E_RESIZE;
    case kCima | kEsquerda: return WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_NW_RESIZE;
    case kCima | kDireita: return WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_NE_RESIZE;
    case kBaixo | kEsquerda: return WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_SW_RESIZE;
    case kBaixo | kDireita: return WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_SE_RESIZE;
    default: return WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_DEFAULT;
    }
  }

  bool BordasDaJanela::tratar(const PointerEvent& evento, ToplevelSurface& janela, InputDispatcher& entrada,
                              WaylandConnection& wayland, float escala) {
    if (evento.type == PointerEvent::Type::Enter || evento.type == PointerEvent::Type::Leave) {
      // o mover/redimensionar do compositor tira o ponteiro sem mandar o soltar
      m_apertado = false;
      m_naBorda = false;
    }
    if (evento.type == PointerEvent::Type::Leave || evento.type == PointerEvent::Type::Axis) {
      return false;
    }
    const bool botao = evento.type == PointerEvent::Type::Button;
    const std::uint32_t borda =
        m_apertado || janela.maximized() || janela.fullscreen()
            ? 0U
            : bordaEm(static_cast<float>(evento.sx), static_cast<float>(evento.sy), static_cast<float>(janela.width()),
                      static_cast<float>(janela.height()), kFaixa * escala, kCanto * escala);
    // o Enter segue para o dispatcher, que guarda o serial e marca o ponteiro dentro
    if (borda == 0 || evento.type == PointerEvent::Type::Enter) {
      if (borda == 0) {
        m_naBorda = false;
      }
      if (botao) {
        m_apertado = evento.pressed;
      }
      return false;
    }
    if (!m_naBorda) {
      entrada.pointerLeave(); // apaga o realce do botão que ficou por baixo
      m_naBorda = true;
    }
    wayland.setCursorShape(wayland.lastInputSerial(), cursorDa(borda));
    if (botao && evento.pressed && evento.button == BTN_LEFT) {
      janela.beginResize(evento.serial, borda);
    }
    return true;
  }

  bool BordasDaJanela::duploClique(std::uint32_t antesMs, std::uint32_t agoraMs, float dx, float dy) noexcept {
    // 400 ms e 6 px: o costume dos desktops; a conta sem sinal aguenta o relógio do Wayland dar a volta
    return antesMs != 0 && agoraMs - antesMs <= 400 && std::hypot(dx, dy) <= 6.0F;
  }

  void BordasDaJanela::pegarBarra(const PointerEvent& evento, ToplevelSurface& janela) {
    const auto x = static_cast<float>(evento.sx);
    const auto y = static_cast<float>(evento.sy);
    if (duploClique(m_barraMs, evento.time, x - m_barraX, y - m_barraY)) {
      m_barraMs = 0; // um terceiro clique começa de novo
      janela.toggleMaximized();
      return;
    }
    m_barraMs = evento.time;
    m_barraX = x;
    m_barraY = y;
    janela.beginMove(evento.serial);
  }

} // namespace norvald
