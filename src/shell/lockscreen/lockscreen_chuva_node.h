#pragma once

#include "render/core/color.h"
#include "render/scene/custom_draw_node.h"
#include "shell/lockscreen/lockscreen_chuva.h"

namespace lockscreen {

  // Desenha a ChuvaVidro com retângulos arredondados (SDF do rect_program): uma gota e um rastro em degradê por gota.
  // Só repinta quando avancar() é chamado; parado, não custa nada.
  class LockscreenChuvaNode : public CustomDrawNode {
  public:
    void definirArea(float largura, float altura) { m_chuva.definirArea(largura, altura); }
    void preaquecer(float segundos) {
      m_chuva.preaquecer(segundos);
      markPaintDirty();
    }
    void avancar(float dtSeg) {
      m_chuva.avancar(dtSeg);
      markPaintDirty();
    }
    void reiniciar() {
      m_chuva.reiniciar();
      markPaintDirty();
    }
    void definirTinta(const Color& tinta) { m_tinta = tinta; }
    [[nodiscard]] const ChuvaVidro& chuva() const noexcept { return m_chuva; }

    void draw(RenderBackend& backend, const CustomDrawContext& context) const override;

  private:
    ChuvaVidro m_chuva;
    Color m_tinta = rgba(0xef / 255.0F, 0xe6 / 255.0F, 0xd4 / 255.0F, 1.0F); // creme; no bege, a ilha usa tinta escura
  };

} // namespace lockscreen
