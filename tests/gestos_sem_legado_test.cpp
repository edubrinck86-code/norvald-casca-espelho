// 20/12/2026 (G1): nenhum gesto padrão da barra pode levar ao painel antigo (control-center), à janela
// de Ajustes antiga (settings-open) nem ao seletor de papel de parede da Noctalia (wallpaper).
#include "config/config_types.h"
#include "shell/bar/widget_gesture_defaults.h"
#include "tests/test_check.h"

#include <array>
#include <string>
#include <string_view>

namespace {

  bool legado(std::string_view acao) {
    return acao.find("control-center") != std::string_view::npos
        || acao.find("settings-open") != std::string_view::npos || acao.find("wallpaper") != std::string_view::npos;
  }

} // namespace

int main() {
  using namespace noctalia::bar;

  // Clique direito no vazio da barra não faz nada.
  TEST_CHECK(deadZoneGestureDefaults().empty());

  constexpr std::array<std::string_view, 24> tipos{
      "battery",    "bluetooth",       "brightness", "caffeine",   "clipboard", "clock",   "color_picker",
      "control-center", "keyboard_layout", "media",   "network",    "nightlight", "notifications", "power_profile",
      "screenshot", "session",         "settings",   "sysmon",     "taskbar",   "theme_mode", "wallpaper",
      "weather",    "workspaces",      "volume",
  };

  for (const auto tipo : tipos) {
    for (const auto& binding : gestureDefaultsForType(tipo)) {
      TEST_CHECK(!legado(binding.action));
    }
  }

  WidgetConfig microfone;
  microfone.type = "volume";
  microfone.settings["device"] = std::string("input");
  for (const auto& binding : gestureDefaultsForType("volume", &microfone)) {
    TEST_CHECK(!legado(binding.action));
  }

  // Os tipos removidos não têm mais gesto padrão.
  TEST_CHECK(gestureDefaultsForType("settings").empty());
  TEST_CHECK(gestureDefaultsForType("wallpaper").empty());
  return 0;
}
