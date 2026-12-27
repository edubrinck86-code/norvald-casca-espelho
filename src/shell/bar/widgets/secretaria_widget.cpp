#include "shell/bar/widgets/secretaria_widget.h"

#include "render/scene/input_area.h"
#include "render/scene/node.h"
#include "shell/norvald/norvald_estilo.h"
#include "ui/builders.h"
#include "ui/palette.h"
#include "ui/style.h"

#include <memory>

namespace {
  constexpr float kPonto = 5.0F;
} // namespace

void SecretariaWidget::create() {
  auto area = ui::inputArea({});
  area->addChild(ui::glyph({.out = &m_glyph, .glyph = "message-2", .glyphSize = Style::baseGlyphSize * m_contentScale,
                            .color = widgetIconColorOr(colorSpecFromRole(ColorRole::OnSurface))}));
  const float lado = kPonto * m_contentScale;
  m_ponto = area->addChild(ui::box({.fill = norvald::estilo::cobre(), .radius = lado * 0.5F, .width = lado, .height = lado,
                                    .visible = false}));
  setRoot(std::move(area));
  sincronizar();
}

void SecretariaWidget::sincronizar() {
  if (m_glyph == nullptr) {
    return;
  }
  const auto ficha = norvald::EstadoSecretaria::instancia().atual();
  m_glyph->setColor(ficha.chama() ? norvald::estilo::cobreClaro()
                                  : widgetIconColorOr(colorSpecFromRole(ColorRole::OnSurface)));
  m_ponto->setVisible(ficha.estado == norvald::EstadoDela::Trabalhando);
  if (ficha.estado != m_estado) {
    m_estado = ficha.estado;
    requestRedraw();
  }
}

void SecretariaWidget::doLayout(Renderer& renderer, float /*containerWidth*/, float /*containerHeight*/) {
  auto* node = root();
  if (m_glyph == nullptr || node == nullptr) {
    return;
  }
  sincronizar();
  m_glyph->setGlyphSize(Style::baseGlyphSize * m_contentScale);
  m_glyph->measure(renderer);
  node->setSize(m_glyph->width(), m_glyph->height());
  m_ponto->setPosition(m_glyph->width() - kPonto * m_contentScale, 0.0F);
}

void SecretariaWidget::doUpdate(Renderer& /*renderer*/) { sincronizar(); }
