#include "shell/bar/widget_gesture_defaults.h"

#include "core/log.h"
#include "scripting/plugin_registry.h"
#include "shell/bar/widgets/volume_widget_definition.h"

#include <array>
#include <vector>

namespace noctalia::bar {

  namespace {

    // R13 (18/12/2026): o clique do meio abria a janela antiga da Noctalia ("Opções avançadas"); saiu.
    constexpr std::span<const GestureBinding> kBuiltinDefaults{};

    // 20/12/2026 (G1): o clique direito no vazio da barra abria o painel antigo; decisão dele: não faz nada.
    constexpr std::span<const GestureBinding> kDeadZoneDefaults{};

    struct TypeDefaults {
      std::string_view type;
      std::span<const GestureBinding> bindings;
    };

    // Widgets whose whole-widget gestures are declared here rather than wired by hand in create().
    constexpr std::array<GestureBinding, 1> kBattery{{{Gesture::Left, "panel-toggle rapido"}}};
    constexpr std::array<GestureBinding, 2> kBluetooth{
        {{Gesture::Left, "panel-toggle rapido"}, {Gesture::Right, "bluetooth-toggle"}}
    };
    constexpr std::array<GestureBinding, 3> kBrightness{
        {{Gesture::Left, "panel-toggle rapido"},
         {Gesture::ScrollUp, "brightness-up"},
         {Gesture::ScrollDown, "brightness-down"}}
    };
    constexpr std::array<GestureBinding, 1> kClipboard{{{Gesture::Left, "panel-toggle clipboard"}}};
    constexpr std::array<GestureBinding, 1> kClock{{{Gesture::Left, "panel-toggle meio"}}};
    constexpr std::array<GestureBinding, 1> kColorPicker{{{Gesture::Left, "color-pick"}}};
    constexpr std::array<GestureBinding, 1> kControlCenter{{{Gesture::Left, "panel-toggle rapido"}}};
    constexpr std::array<GestureBinding, 2> kNetwork{
        {{Gesture::Left, "panel-toggle rapido"}, {Gesture::Right, "network-toggle"}}
    };
    constexpr std::array<GestureBinding, 1> kCaffeine{{{Gesture::Left, "caffeine-toggle"}}};
    constexpr std::array<GestureBinding, 1> kKeyboardLayout{{{Gesture::Left, "keyboard-layout-cycle"}}};
    // Thumb buttons skip tracks; scroll up matches forward.
    constexpr std::array<GestureBinding, 6> kMedia{
        {{Gesture::Left, "panel-toggle rapido"},
         {Gesture::Right, "media toggle"},
         {Gesture::Back, "media previous"},
         {Gesture::Forward, "media next"},
         {Gesture::ScrollUp, "media next"},
         {Gesture::ScrollDown, "media previous"}}
    };
    // Left is a plain on/off toggle, right flips the always-on override.
    constexpr std::array<GestureBinding, 2> kNightlight{
        {{Gesture::Left, "nightlight-toggle"}, {Gesture::Right, "nightlight-force-toggle"}}
    };
    // R1 (18/12/2026): o clique direito do sino ligava o silêncio sem aviso; o Não perturbe fica no painel rápido.
    constexpr std::array<GestureBinding, 1> kNotification{
        {{Gesture::Left, "panel-toggle meio"}}
    };
    // Left steps toward performance, right back toward power-saver; scroll up matches left.
    constexpr std::array<GestureBinding, 4> kPowerProfile{
        {{Gesture::Left, "power-cycle next"},
         {Gesture::Right, "power-cycle prev"},
         {Gesture::ScrollUp, "power-cycle next"},
         {Gesture::ScrollDown, "power-cycle prev"}}
    };
    constexpr std::array<GestureBinding, 1> kScreenshot{{{Gesture::Left, "screenshot-region"}}};
    // 26/12: já aberta, o segundo norvald-secretaria só traz a janela
    constexpr std::array<GestureBinding, 2> kSecretaria{
        {{Gesture::Left, "exec systemd-run --user --scope --quiet --collect norvald-secretaria"},
         {Gesture::Right, "exec systemd-run --user --scope --quiet --collect norvald-secretaria"}}
    };
    constexpr std::array<GestureBinding, 1> kSession{{{Gesture::Left, "panel-toggle session"}}};
    constexpr std::array<GestureBinding, 2> kTaskbar{
        {{Gesture::ScrollUp, "taskbar-cycle prev"}, {Gesture::ScrollDown, "taskbar-cycle next"}}
    };
    constexpr std::array<GestureBinding, 2> kWorkspaces{
        {{Gesture::ScrollUp, "workspace-switch prev"}, {Gesture::ScrollDown, "workspace-switch next"}}
    };
    constexpr std::array<GestureBinding, 1> kSysmon{{{Gesture::Left, "panel-toggle rapido"}}};
    constexpr std::array<GestureBinding, 1> kThemeMode{{{Gesture::Left, "theme-mode-toggle"}}};
    constexpr std::array<GestureBinding, 4> kVolumeOutput{
        {{Gesture::Left, "panel-toggle rapido"},
         {Gesture::Right, "volume-mute"},
         {Gesture::ScrollUp, "volume-up"},
         {Gesture::ScrollDown, "volume-down"}}
    };
    // A volume widget set to the microphone drives the source, not the sink.
    constexpr std::array<GestureBinding, 4> kVolumeInput{
        {{Gesture::Left, "panel-toggle rapido"},
         {Gesture::Right, "mic-mute"},
         {Gesture::ScrollUp, "mic-volume-up"},
         {Gesture::ScrollDown, "mic-volume-down"}}
    };
    constexpr std::array<GestureBinding, 1> kWeather{{{Gesture::Left, "panel-toggle rapido"}}};

    constexpr std::array<TypeDefaults, 22> kTypeDefaults{{
        {"battery", kBattery},
        {"bluetooth", kBluetooth},
        {"brightness", kBrightness},
        {"caffeine", kCaffeine},
        {"clipboard", kClipboard},
        {"clock", kClock},
        {"color_picker", kColorPicker},
        {"control-center", kControlCenter},
        {"keyboard_layout", kKeyboardLayout},
        {"media", kMedia},
        {"network", kNetwork},
        {"nightlight", kNightlight},
        {"notifications", kNotification},
        {"power_profile", kPowerProfile},
        {"screenshot", kScreenshot},
        {"secretaria", kSecretaria},
        {"session", kSession},
        {"sysmon", kSysmon},
        {"taskbar", kTaskbar},
        {"theme_mode", kThemeMode},
        {"weather", kWeather},
        {"workspaces", kWorkspaces},
    }};

    struct TypeReserved {
      std::string_view type;
      GestureMask gestures;
    };

    const std::array<TypeReserved, 4> kTypeReserved{{
        // Left activates an individual workspace.
        {"workspaces", GestureMask{Gesture::Left}},
        // Left activates a task, middle closes it.
        {"taskbar", GestureMask{Gesture::Left, Gesture::Middle}},
        // Left activates a tray item, right opens its menu.
        {"tray", GestureMask{Gesture::Left, Gesture::Right}},
        // Right opens the capture menu, a popup anchored to this widget.
        {"screenshot", GestureMask{Gesture::Right}},
    }};

    constexpr Logger kLog("bar.actions");

    // A plugin [[widget]] entry declares its defaults in plugin.toml, where the settings GUI can
    // read them too. The manifest parser keeps them as strings, so the vocabulary is checked here.
    std::vector<GestureBinding> pluginGestureDefaults(std::string_view type) {
      auto& registry = scripting::PluginRegistry::instance();
      registry.ensureScanned();
      const auto resolved = registry.resolve(type);
      if (!resolved.has_value() || resolved->entry->kind != scripting::PluginEntryKind::Widget) {
        return {};
      }

      std::vector<GestureBinding> bindings;
      bindings.reserve(resolved->entry->widgetActions.size());
      for (const auto& [gestureKey, action] : resolved->entry->widgetActions) {
        const auto gesture = parseGestureKey(gestureKey);
        if (!gesture.has_value()) {
          kLog.error("{}: [widget.actions] '{}' is not a gesture", type, gestureKey);
          continue;
        }
        bindings.push_back(GestureBinding{*gesture, action});
      }
      return bindings;
    }

  } // namespace

  std::span<const GestureBinding> builtinGestureDefaults() noexcept { return kBuiltinDefaults; }

  std::span<const GestureBinding> deadZoneGestureDefaults() noexcept { return kDeadZoneDefaults; }

  std::vector<GestureBinding> gestureDefaultsForType(std::string_view type, const WidgetConfig* config) {
    const auto collect = [](std::span<const GestureBinding> bindings) {
      return std::vector<GestureBinding>(bindings.begin(), bindings.end());
    };

    if (type == "volume") {
      const auto device = volumeWidgetDefinition().resolve(config, type).device;
      return collect(
          device == VolumeWidgetTarget::Input ? std::span<const GestureBinding>(kVolumeInput)
                                              : std::span<const GestureBinding>(kVolumeOutput)
      );
    }
    for (const auto& entry : kTypeDefaults) {
      if (entry.type == type) {
        return collect(entry.bindings);
      }
    }
    return pluginGestureDefaults(type);
  }

  GestureMask reservedGesturesForType(std::string_view type) noexcept {
    for (const auto& entry : kTypeReserved) {
      if (entry.type == type) {
        return entry.gestures;
      }
    }
    return {};
  }

  std::unordered_map<std::string, std::string>
  defaultActionsForType(std::string_view type, const WidgetConfig* config) {
    std::unordered_map<std::string, std::string> actions;
    const auto apply = [&actions](std::span<const GestureBinding> bindings) {
      for (const auto& binding : bindings) {
        actions[std::string(gestureConfigKey(binding.gesture))] = std::string(binding.action);
      }
    };
    apply(builtinGestureDefaults());
    const auto typeDefaults = gestureDefaultsForType(type, config);
    apply(typeDefaults);
    return actions;
  }

} // namespace noctalia::bar
