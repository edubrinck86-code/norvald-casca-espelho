#include "shell/bar/widgets/clock_widget.h"

#include "system/weather_service.h"
#include "ui/controls/box.h"
#include "ui/controls/glyph.h"

#include <format>

#include "render/core/renderer.h"
#include "render/scene/input_area.h"
#include "render/scene/node.h"
#include "shell/norvald/ilha_controle.h"
#include "shell/panel/panel_manager.h"
#include "time/time_format.h"
#include "ui/builders.h"
#include "ui/palette.h"
#include "ui/style.h"

#include <algorithm>
#include <cmath>

namespace {
  constexpr float kStackedPrimaryScale = 0.72F;
  constexpr float kStackedSecondaryScale = 0.62F;
  constexpr float kStackedPrimaryScaleNoCapsule = 0.80F;
  constexpr float kStackedSecondaryScaleNoCapsule = 0.72F;

  std::pair<std::string_view, std::string_view> splitFirstLine(std::string_view text) {
    const std::size_t newline = text.find('\n');
    if (newline == std::string_view::npos) {
      return {text, {}};
    }
    return {text.substr(0, newline), text.substr(newline + 1)};
  }
} // namespace

ClockWidget::ClockWidget(wl_output* output, Options options)
    : m_output(output), m_format(std::move(options.format)), m_verticalFormat(std::move(options.verticalFormat)),
      m_tooltipFormat(std::move(options.tooltipFormat)), m_timezone(std::move(options.timezone)),
      m_labelShowsSeconds(formatShowsSeconds(m_format) || formatShowsSeconds(m_verticalFormat)),
      m_tooltipShowsSeconds(formatShowsSeconds(m_tooltipFormat)) {}

bool ClockWidget::wantsSecondTicks() const {
  if (m_labelShowsSeconds) {
    return true;
  }
  // Tooltip text is only regenerated on update, so a seconds-bearing tooltip
  // needs ticks while it can be showing, i.e. while the clock is hovered.
  const auto* area = static_cast<const InputArea*>(root());
  return m_tooltipShowsSeconds && showsTooltip() && area != nullptr && area->hovered();
}

std::string ClockWidget::formatTimeText() const {
  if (!m_isVertical) {
    if (!m_timezone.empty()) {
      return formatTimezoneTime(m_format.c_str(), m_timezone);
    }
    return formatLocalTime(m_format.c_str());
  }

  if (!m_verticalFormat.empty()) {
    if (!m_timezone.empty()) {
      return formatTimezoneTime(m_verticalFormat.c_str(), m_timezone);
    }
    return formatLocalTime(m_verticalFormat.c_str());
  }

  // Fallback for vertical bars when no explicit vertical_format is configured:
  // stack each whitespace- or colon-separated token on its own line so "21:15"
  // splits into "21" / "15". Matches Pango's lineBudget (1 + '\n' count) so
  // nothing gets ellipsized unless a single token is wider than the bar.
  auto text = m_timezone.empty() ? formatLocalTime(m_format.c_str()) : formatTimezoneTime(m_format.c_str(), m_timezone);
  std::string out;
  out.reserve(text.size());
  bool lastWasBreak = true;
  for (char c : text) {
    const bool isBreak = (c == ' ' || c == '\t' || c == ':');
    if (isBreak) {
      if (!lastWasBreak) {
        out.push_back('\n');
        lastWasBreak = true;
      }
    } else {
      out.push_back(c);
      lastWasBreak = false;
    }
  }
  if (!out.empty() && out.back() == '\n') {
    out.pop_back();
  }
  return out;
}

std::string ClockWidget::formatTooltipText() const {
  if (m_tooltipFormat.empty()) {
    return {};
  }

  if (!m_timezone.empty()) {
    return formatTimezoneTime(m_tooltipFormat.c_str(), m_timezone);
  }
  return formatLocalTime(m_tooltipFormat.c_str());
}

void ClockWidget::create() {
  // 18/12/2026: o hover que abria a barra de busca saiu (R7); o clique continua abrindo avisos, tarefas e agenda.
  auto area = ui::inputArea({});
  // 21/12 (v4, U2): mouse parado na pílula espia (IlhaControle decide a intenção de 250 ms e a folga de 300 ms);
  // o clique segue pelo gesto de sempre e abre o painel do meio.
  area->setOnEnter([this](const InputArea::PointerData&) { norvald::IlhaControle::instancia().pilulaEntrou(m_output); });
  area->setOnMotion([](const InputArea::PointerData&) { norvald::IlhaControle::instancia().pilulaMoveu(); });
  area->setOnLeave([] { norvald::IlhaControle::instancia().pilulaSaiu(); });
  area->addChild(
      ui::label({
          .out = &m_label,
          .fontSize = Style::fontSizeBody * fontScale(),
          .fontWeight = labelFontWeight(),
          .fontFamily = labelFontFamily(),
          .fontFeatures = "tnum",
          .textAlign = TextAlign::Center,
      })
  );

  // 22/12 (ele: "o do clima não abre info"): o clima tem área própria; o clique abre a ficha do clima (meio "clima")
  area->addChild(ui::inputArea({.out = &m_climaArea, .propagateEvents = false, .visible = false, .onClick = [](const InputArea::PointerData&) {
    auto& pm = PanelManager::instance();
    if (pm.isOpenPanel("meio")) {
      pm.closePanelById("meio"); // segundo clique fecha
    } else if (!norvald::IlhaControle::instancia().meioFechouAgora()) {
      pm.openPanel("meio", PanelOpenRequest{.context = "clima"});
    }
  }}));
  // Norvald v4: fio (.sep) e clima na mesma linha da hora
  area->addChild(ui::box({.out = &m_fio, .fill = fixedColorSpec(rgba(226 / 255.0F, 210 / 255.0F, 186 / 255.0F, 0.22F)),
                          .width = 1.0F, .height = 14.0F, .visible = false}));
  area->addChild(ui::glyph({.out = &m_climaIcone, .glyph = "cloud", .glyphSize = Style::fontSizeBody * fontScale(),
                            .visible = false}));
  area->addChild(ui::label({.out = &m_clima, .fontSize = Style::fontSizeBody * fontScale() * 0.78F,
                            .fontFamily = labelFontFamily(), .fontFeatures = "tnum", .visible = false}));
  area->addChild(
      ui::label({
          .out = &m_secondaryLabel,
          .fontSize = Style::fontSizeBody * fontScale() * kStackedSecondaryScale,
          .fontWeight = labelFontWeight(),
          .fontFamily = labelFontFamily(),
          .fontFeatures = "tnum",
          .textAlign = TextAlign::Center,
          .visible = false,
      })
  );

  setRoot(std::move(area));
}

void ClockWidget::doLayout(Renderer& renderer, float containerWidth, float containerHeight) {
  auto* rootNode = root();
  if (m_label == nullptr || m_secondaryLabel == nullptr || rootNode == nullptr) {
    return;
  }
  m_isVertical = containerHeight > containerWidth;
  update(renderer);
  const ColorSpec foreground = widgetForegroundOr(colorSpecFromRole(ColorRole::OnSurface));
  m_label->setColor(foreground);
  m_secondaryLabel->setColor(foreground);
  if (m_clima != nullptr) {
    m_clima->setColor(fixedColorSpec(rgba(0xc3 / 255.0F, 0xb8 / 255.0F, 0xa6 / 255.0F, 1.0F))); // tinta2
    // 22/12 (ele: "o ícone do clima"): o mesmo âmbar da ficha do clima, não o cinza do texto
    m_climaIcone->setColor(fixedColorSpec(rgba(0xe0 / 255.0F, 0xa1 / 255.0F, 0x5e / 255.0F, 1.0F)));
  }

  const bool showSecondary = !m_isVertical && !m_lastSecondaryText.empty();
  const bool noCapsule = !barCapsuleSpec().enabled;
  const float stackedPrimaryScale = noCapsule ? kStackedPrimaryScaleNoCapsule : kStackedPrimaryScale;
  const float stackedSecondaryScale = noCapsule ? kStackedSecondaryScaleNoCapsule : kStackedSecondaryScale;
  float primaryFontSize = Style::fontSizeBody * fontScale() * (showSecondary ? stackedPrimaryScale : 1.0F);
  float secondaryFontSize = Style::fontSizeBody * fontScale() * stackedSecondaryScale;
  const FontWeight fontWeight = labelFontWeight();

  // Horizontal clocks use single-line metrics unless the configured format
  // explicitly contains line breaks.
  m_label->setFontSize(primaryFontSize);
  m_label->setFontWeight(fontWeight);
  m_secondaryLabel->setFontWeight(fontWeight);
  m_secondaryLabel->setFontSize(secondaryFontSize);
  m_label->setMaxLines(m_isVertical ? 0 : 1);
  m_label->setMinWidth(0.0F);
  m_label->setMaxWidth(m_isVertical ? containerWidth : 0.0F);
  m_label->measure(renderer);

  m_secondaryLabel->setVisible(showSecondary);
  m_secondaryLabel->setMaxLines(0);
  m_secondaryLabel->setMinWidth(0.0F);
  m_secondaryLabel->setMaxWidth(0.0F);
  if (showSecondary) {
    m_secondaryLabel->measure(renderer);
  }

  float width = showSecondary ? std::max(m_label->width(), m_secondaryLabel->width()) : m_label->width();
  float height = showSecondary ? m_label->height() + m_secondaryLabel->height() : m_label->height();
  if (!m_isVertical && showSecondary && containerHeight > 0.0F && height > containerHeight) {
    const float fitScale = std::min(containerHeight / height, 1.0F);
    primaryFontSize *= fitScale;
    secondaryFontSize *= fitScale;
    m_label->setFontSize(primaryFontSize);
    m_secondaryLabel->setFontSize(secondaryFontSize);
    m_label->measure(renderer);
    m_secondaryLabel->measure(renderer);
    width = std::max(m_label->width(), m_secondaryLabel->width());
    height = m_label->height() + m_secondaryLabel->height();
  }

  if (showSecondary) {
    const auto primaryMetrics =
        renderer.measureText(m_lastPrimaryText, primaryFontSize, m_label->font(), 0.0F, 1, TextAlign::Start);
    const auto secondaryMetrics = renderer.measureText(
        m_lastSecondaryText, secondaryFontSize, m_secondaryLabel->font(), 0.0F, 1, TextAlign::Start
    );
    const float primaryInkWidth = std::max(0.0F, primaryMetrics.inkRight - primaryMetrics.inkLeft);
    const float secondaryInkWidth = std::max(0.0F, secondaryMetrics.inkRight - secondaryMetrics.inkLeft);
    width = std::max({width, primaryInkWidth, secondaryInkWidth});
    const float centerX = width * 0.5F;
    const float primaryInkCenterX = (primaryMetrics.inkLeft + primaryMetrics.inkRight) * 0.5F;
    const float secondaryInkCenterX = (secondaryMetrics.inkLeft + secondaryMetrics.inkRight) * 0.5F;
    m_label->setPosition(std::round(centerX - primaryInkCenterX), 0.0F);
    m_secondaryLabel->setPosition(std::round(centerX - secondaryInkCenterX), m_label->height());
  } else if (m_norvald && !m_isVertical) {
    // v4 (22/12, lado a lado com o protótipo): uma linha só — hora e data em Caslon, fio, clima
    m_label->setPosition(0.0F, 0.0F);
  } else {
    m_label->setPosition(0.0F, 0.0F);
  }

  const bool comClima = m_norvald && !m_isVertical && !showSecondary && m_clima != nullptr && !m_lastClima.empty();
  if (m_clima != nullptr) {
    m_clima->setVisible(comClima);
    m_climaIcone->setVisible(comClima);
    m_fio->setVisible(comClima);
    m_climaArea->setVisible(comClima);
  }
  if (comClima) {
    // .il-clima: 12 px em tinta2; .sep: 1×14 em linha-forte; vão de 4 + padding 6 (protótipo, .il-comp)
    const float k = contentScale();
    const float tam = primaryFontSize * 0.86F;
    m_clima->setFontSize(tam);
    m_climaIcone->setGlyphSize(tam * 1.2F);
    m_clima->measure(renderer);
    m_climaIcone->measure(renderer);
    const float vao = std::round(10.0F * k);
    const float altura = std::max({height, m_clima->height(), m_climaIcone->height()});
    float x = width + vao;
    m_fio->setSize(std::max(1.0F, k), std::round(14.0F * k));
    m_fio->setPosition(x, std::round((altura - m_fio->height()) * 0.5F));
    x += m_fio->width() + vao;
    m_climaIcone->setPosition(x, std::round((altura - m_climaIcone->height()) * 0.5F));
    x += m_climaIcone->width() + std::round(5.0F * k);
    m_clima->setPosition(x, std::round((altura - m_clima->height()) * 0.5F));
    m_label->setPosition(m_label->x(), std::round((altura - m_label->height()) * 0.5F));
    width = x + m_clima->width();
    height = altura;
    // área do clique: do fio até o fim, altura inteira
    m_climaArea->setPosition(m_fio->x() + m_fio->width(), 0.0F);
    m_climaArea->setSize(width - m_climaArea->x(), altura);
  }
  rootNode->setSize(width, height);
}

void ClockWidget::doUpdate(Renderer& renderer) {
  if (m_label == nullptr || m_secondaryLabel == nullptr) {
    return;
  }

  auto text = formatTimeText();
  if (text != m_lastText) {
    m_lastText = std::move(text);
  }

  std::string primaryText = m_lastText;
  std::string secondaryText;
  if (!m_isVertical) {
    const auto [primary, secondary] = splitFirstLine(m_lastText);
    primaryText = std::string(primary);
    secondaryText = std::string(secondary);
  }

  // v4 (22/12): "HH:MM  •  data" vira markup: hora em Caslon 600, ponto apagado, data em Caslon itálico (tinta2)
  m_norvald = false;
  if (!m_isVertical && secondaryText.empty()) {
    if (const auto pos = primaryText.find("  \xE2\x80\xA2"); pos != std::string::npos) {
      const auto esc = [](std::string_view t) {
        std::string r;
        for (const char c : t) {
          if (c == '&') r += "&amp;"; else if (c == '<') r += "&lt;"; else if (c == '>') r += "&gt;"; else r += c;
        }
        return r;
      };
      std::string data = primaryText.substr(pos + 5); // depois de "  •"
      while (!data.empty() && data.front() == ' ') data.erase(0, 1);
      primaryText = std::format(
          "<span font_family=\"Libre Caslon Text\" weight=\"600\" foreground=\"#ece3d3\">{}</span>"
          "<span foreground=\"#a69c89\">  \xC2\xB7  </span>"
          "<span font_family=\"Libre Caslon Text\" style=\"italic\" foreground=\"#c3b8a6\">{}</span>",
          esc(primaryText.substr(0, pos)), esc(data));
      m_norvald = true;
    }
  }
  m_label->setUseMarkup(m_norvald);

  // Norvald: "27° · Nublado" com o ícone do tempo
  if (m_clima != nullptr) {
    std::string clima;
    std::string icone = "cloud";
    if (m_weather != nullptr && m_weather->hasData()) {
      const auto& w = m_weather->snapshot();
      clima = std::format("{:.0f}°", m_weather->displayTemperature(w.current.temperatureC)); // .il-clima: "⛅ 27°"
      icone = std::string(WeatherService::glyphForCode(w.current.weatherCode, w.current.isDay));
    }
    if (clima != m_lastClima) {
      m_lastClima = clima;
      m_clima->setText(clima);
      m_climaIcone->setGlyph(icone);
      requestUpdate();
    }
  }

  if (primaryText != m_lastPrimaryText) {
    m_lastPrimaryText = std::move(primaryText);
    m_label->setText(m_lastPrimaryText);
    m_label->measure(renderer);
  }
  if (secondaryText != m_lastSecondaryText) {
    m_lastSecondaryText = std::move(secondaryText);
    m_secondaryLabel->setText(m_lastSecondaryText);
    m_secondaryLabel->measure(renderer);
  }

  if (auto* area = static_cast<InputArea*>(root()); area != nullptr) {
    std::string tooltipText = formatTooltipText();

    if (tooltipText.empty()) {
      m_lastTooltipText.clear();
      area->clearTooltip();
    } else if (tooltipText != m_lastTooltipText) {
      m_lastTooltipText = std::move(tooltipText);
      area->setTooltip(m_lastTooltipText);
    }
  }
}
