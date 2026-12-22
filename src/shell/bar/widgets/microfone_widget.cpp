#include "shell/bar/widgets/microfone_widget.h"

#include "pipewire/pipewire_service.h"
#include "render/scene/input_area.h"
#include "render/scene/node.h"
#include "shell/norvald/microfone_em_uso.h"
#include "ui/builders.h"
#include "ui/palette.h"
#include "ui/style.h"

#include <utility>
#include <vector>

MicrofoneWidget::MicrofoneWidget(PipeWireService* pipewire) : m_pipewire(pipewire) {}

void MicrofoneWidget::create() {
  auto area = ui::inputArea({
      .out = &m_area,
      .tooltipProvider = [this] -> TooltipContent {
        if (m_dica.empty()) {
          return std::monostate{};
        }
        return TooltipContent{m_dica};
      },
  });
  area->setOnClick([this](const InputArea::PointerData&) { requestPanelToggle("central", "sound"); });
  area->addChild(ui::glyph({
      .out = &m_glyph,
      .glyph = "microphone",
      .glyphSize = Style::baseGlyphSize * m_contentScale,
      .color = widgetIconColorOr(colorSpecFromRole(ColorRole::Primary)),
  }));
  setRoot(std::move(area));
  sincronizar();
}

void MicrofoneWidget::sincronizar() {
  std::vector<norvald::FluxoCaptura> fluxos;
  if (m_pipewire != nullptr) {
    for (const auto& c : m_pipewire->privacyState().captures) {
      fluxos.push_back({.app = c.appName, .ehMicrofone = c.kind == PrivacyCaptureKind::Microphone});
    }
  }
  const bool emUso = norvald::microfoneEmUso(fluxos);
  std::string dica = norvald::dicaMicrofone(fluxos);

  if (auto* raiz = root(); raiz != nullptr) {
    raiz->setVisible(emUso);
    raiz->setParticipatesInLayout(emUso);
    if (!emUso) {
      raiz->setSize(0.0F, 0.0F);
    }
  }
  if (emUso == m_emUso && dica == m_dica) {
    return;
  }
  m_emUso = emUso;
  m_dica = std::move(dica);
  if (m_area != nullptr) {
    m_area->requestTooltipRefresh();
  }
  requestRedraw();
}

void MicrofoneWidget::doUpdate(Renderer&) { sincronizar(); }

void MicrofoneWidget::doLayout(Renderer& renderer, float /*containerWidth*/, float /*containerHeight*/) {
  auto* raiz = root();
  if (m_glyph == nullptr || raiz == nullptr) {
    return;
  }
  sincronizar();
  if (!m_emUso) {
    raiz->setSize(0.0F, 0.0F);
    return;
  }
  m_glyph->setGlyphSize(Style::baseGlyphSize * m_contentScale);
  m_glyph->setColor(widgetIconColorOr(colorSpecFromRole(ColorRole::Primary)));
  m_glyph->measure(renderer);
  m_glyph->setPosition(0.0F, 0.0F);
  raiz->setSize(m_glyph->width(), m_glyph->height());
}
