#pragma once

#include <cstdint>

class InputDispatcher;
class ToplevelSurface;
class WaylandConnection;
struct PointerEvent;

namespace norvald {

  // As bordas de redimensionar das janelas da casca (sem moldura do compositor, a própria janela pega a borda).
  class BordasDaJanela {
  public:
    static constexpr float kFaixa = 6.0F;
    static constexpr float kCanto = 14.0F;

    // Valores de xdg_toplevel_resize_edge (cima 1, baixo 2, esquerda 4, direita 8, cantos somados); 0 = nenhuma.
    [[nodiscard]] static std::uint32_t bordaEm(float x, float y, float largura, float altura, float faixa,
                                               float canto) noexcept;
    // Forma do wp_cursor_shape_device_v1 para a borda.
    [[nodiscard]] static std::uint32_t cursorDa(std::uint32_t borda) noexcept;

    // Chamar antes do InputDispatcher; true = o evento era da borda e já foi tratado.
    bool tratar(const PointerEvent& evento, ToplevelSurface& janela, InputDispatcher& entrada,
                WaylandConnection& wayland, float escala);

    // Botão esquerdo na barra, fora de controle: arrasta; o segundo aperto rápido no mesmo lugar maximiza ou restaura.
    void pegarBarra(const PointerEvent& evento, ToplevelSurface& janela);
    [[nodiscard]] static bool duploClique(std::uint32_t antesMs, std::uint32_t agoraMs, float dx, float dy) noexcept;

  private:
    std::uint32_t m_barraMs = 0; // 0 = nenhum aperto à espera do segundo
    float m_barraX = 0.0F;
    float m_barraY = 0.0F;
    bool m_naBorda = false;
    bool m_apertado = false; // arrasto começado dentro da janela não vira redimensionar ao passar na borda
  };

} // namespace norvald
