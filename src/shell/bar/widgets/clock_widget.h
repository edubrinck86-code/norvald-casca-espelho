#pragma once

#include "core/timer_manager.h"

#include "shell/bar/widget.h"

#include <cstdint>
#include <string>

class Box;
class InputArea;
class Glyph;
class Label;
class WeatherService;
struct wl_output;

class ClockWidget : public Widget {
public:
  struct Options {
    std::string format = "{:%H:%M}";
    std::string verticalFormat;
    std::string tooltipFormat;
    std::string timezone;
  };

  ClockWidget(wl_output* output, Options options);

  void create() override;
  bool wantsSecondTicks() const override;
  // Norvald (14/12): clima numa 2ª linha, embaixo da hora (decisão dele: "embaixo da hora, na barra")
  void setWeather(WeatherService* weather) noexcept { m_weather = weather; }

private:
  std::string formatTimeText() const;
  std::string formatTooltipText() const;
  void doLayout(Renderer& renderer, float containerWidth, float containerHeight) override;
  void doUpdate(Renderer& renderer) override;
  wl_output* m_output = nullptr; // a saída da barra: é onde a ilha espiada abre
  std::string m_format;
  std::string m_verticalFormat;
  std::string m_tooltipFormat;
  std::string m_timezone;
  // Classified once at construction: wantsSecondTicks() runs on every poll
  // preparation, and the formats never change after the widget is built.
  bool m_labelShowsSeconds = false;
  bool m_tooltipShowsSeconds = false;
  bool m_isVertical = false;
  Label* m_label = nullptr;
  Label* m_secondaryLabel = nullptr;
  bool m_norvald = false; // v4: hora · data em Caslon com markup, numa linha só
  Box* m_fio = nullptr;
  InputArea* m_climaArea = nullptr; // 22/12: clique no clima abre a ficha    // v4: o fio entre a data e o clima (.sep do protótipo)
  WeatherService* m_weather = nullptr;
  Glyph* m_climaIcone = nullptr;
  Label* m_clima = nullptr;
  std::string m_lastClima;
  std::string m_lastText;
  std::string m_lastPrimaryText;
  std::string m_lastSecondaryText;
  std::string m_lastTooltipText;
};
