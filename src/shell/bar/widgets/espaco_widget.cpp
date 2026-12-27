#include "shell/bar/widgets/espaco_widget.h"

#include "compositors/compositor_platform.h"
#include "compositors/workspace_backend.h"
#include "render/scene/input_area.h"
#include "shell/norvald/espacos_panel.h"
#include "ui/builders.h"
#include "ui/palette.h"
#include "ui/style.h"

#include <cmath>

EspacoWidget::EspacoWidget(CompositorPlatform& platform, wl_output* output) : m_platform(platform), m_output(output) {}

void EspacoWidget::create() {
  auto area = ui::inputArea({});
  area->setOnClick([this](const InputArea::PointerData&) { requestPanelToggle("espacos"); });
  area->addChild(ui::glyph({
      .out = &m_glyph,
      .glyph = "layout-grid",
      .glyphSize = Style::baseGlyphSize * m_contentScale,
      .color = colorSpecFromRole(ColorRole::Primary),
  }));
  area->addChild(ui::label({
      .out = &m_nome,
      .fontSize = Style::fontSizeBody * m_contentScale,
      .fontWeight = FontWeight::Bold,
      .color = colorSpecFromRole(ColorRole::OnSurface),
      .maxLines = 1,
  }));
  setRoot(std::move(area));
}

std::string EspacoWidget::nomeAtivo() const {
  for (const auto& w : m_platform.workspaces(m_output)) {
    if (w.active) {
      return norvald::nomeDoEspaco(w);
    }
  }
  for (const auto& w : m_platform.workspaces()) {
    if (w.active) {
      return norvald::nomeDoEspaco(w);
    }
  }
  return "Área 1";
}

void EspacoWidget::doLayout(Renderer& renderer, float /*containerWidth*/, float containerHeight) {
  if (m_glyph == nullptr || m_nome == nullptr) {
    return;
  }
  doUpdate(renderer);
  m_nome->setColor(widgetForegroundOr(colorSpecFromRole(ColorRole::OnSurface)));
  m_glyph->measure(renderer);
  m_nome->measure(renderer);
  const float folga = std::round(7.0F * m_contentScale); // .tb: gap 7 entre ícone e nome
  const float altura = std::max(m_glyph->height(), m_nome->height());
  m_glyph->setPosition(0.0F, std::round((altura - m_glyph->height()) * 0.5F));
  m_nome->setPosition(m_glyph->width() + folga, std::round((altura - m_nome->height()) * 0.5F));
  if (auto* node = root(); node != nullptr) {
    node->setSize(m_glyph->width() + folga + m_nome->width(), altura);
  }
  (void)containerHeight;
}

void EspacoWidget::doUpdate(Renderer& renderer) {
  if (m_nome == nullptr) {
    return;
  }
  const std::string nome = nomeAtivo();
  if (nome != m_ultimo) {
    m_ultimo = nome;
    m_nome->setText(nome);
    m_nome->measure(renderer);
    requestUpdate();
  }
}
