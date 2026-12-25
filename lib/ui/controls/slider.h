#pragma once

#include <optional>

#include "ui/controls/flex.h"
#include "ui/style.h"

#include <functional>

class InputArea;
class RectNode;

class Slider : public Flex {
public:
  Slider();

  void setRange(double minValue, double maxValue);
  void setStep(double step);
  void setValue(double value);
  void setEnabled(bool enabled);
  void setTrackHeight(float height);
  void setThumbSize(float size);
  void setControlHeight(float height);
  void setWheelAdjustEnabled(bool enabled);
  void setOnValueChanged(std::function<void(double)> callback);
  void setOnDragEnd(std::function<void()> callback);
  // Norvald (14/12/2026): cores próprias (o rápido do protótipo: trilho claro fino, preenchido e ponto musgo)
  void setColors(std::optional<Color> track, std::optional<Color> fill, std::optional<Color> thumb);

  double value() const noexcept { return m_value; }
  double minValue() const noexcept { return m_min; }
  double maxValue() const noexcept { return m_max; }
  bool enabled() const noexcept { return m_enabled; }
  bool dragging() const noexcept;

private:
  void doLayout(Renderer& renderer) override;
  LayoutSize doMeasure(Renderer& renderer, const LayoutConstraints& constraints) override;
  void doArrange(Renderer& renderer, const LayoutRect& rect) override;
  void updateFromLocalX(float x);
  void updateGeometry();
  void applyVisualState();
  float normalizedValue() const noexcept;
  double snapped(double value) const noexcept;

  RectNode* m_track = nullptr;
  RectNode* m_fill = nullptr;
  RectNode* m_thumb = nullptr;
  InputArea* m_inputArea = nullptr;

  std::function<void(double)> m_onValueChanged;
  std::function<void()> m_onDragEnd;

  double m_min = 0.0;
  double m_max = 100.0;
  double m_step = 1.0;
  double m_value = 50.0;
  bool m_enabled = true;
  bool m_wheelAdjustEnabled = true;
  std::optional<Color> m_corTrilho;
  std::optional<Color> m_corCheio;
  std::optional<Color> m_corPonto;
  float m_trackHeight = Style::sliderTrackHeight;
  float m_thumbSizePx = Style::sliderThumbSize;
  float m_controlHeightPx = Style::controlHeight;
};
