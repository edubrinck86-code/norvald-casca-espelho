#include "shell/norvald/ajustes_mapa.h"

#include <algorithm>
#include <initializer_list>
#include <iterator>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace norvald {
  namespace {

    using settings::SettingEntry;
    using S = settings::SettingsSection;

    enum class Destino { Fica, Sai };

    std::string_view ultimo(const SettingEntry& o) { return o.path.empty() ? std::string_view{} : o.path.back(); }

    bool caminhoComeca(const SettingEntry& o, std::initializer_list<std::string_view> prefixo) {
      if (o.path.size() < prefixo.size()) {
        return false;
      }
      return std::equal(prefixo.begin(), prefixo.end(), o.path.begin());
    }

    bool umDe(std::string_view valor, std::initializer_list<std::string_view> lista) {
      return std::ranges::find(lista, valor) != lista.end();
    }

    void mover(SettingEntry& o, S secao, std::string grupo) {
      o.section = secao;
      o.group = std::move(grupo);
    }

    void tecnico(SettingEntry& o) { o.advanced = true; }

    // Regras que valem para qualquer seção (o "repetido" do mapa).
    Destino regrasGerais(SettingEntry& o) {
      const std::string_view fim = ultimo(o);
      // Posição de cada painel: o lugar é o do protótipo (rápido embaixo da pílula, meio embaixo da hora).
      if (caminhoComeca(o, {"shell", "panel"})
          && (fim.ends_with("_placement") || fim.ends_with("_position") || fim.starts_with("open_near_click_"))) {
        return Destino::Sai;
      }
      // Colorir ícones aparecia em 9 lugares; fica à vista só o geral (Personalização › Interface).
      if (fim.find("colorize") != std::string_view::npos && !caminhoComeca(o, {"shell", "app_icon_color"})) {
        tecnico(o);
      }
      // Borda, opacidade e sombra por componente: o vidro do protótipo é fixo.
      if (umDe(fim, {"border", "border_color", "border_width", "background_opacity", "shadow"})) {
        tecnico(o);
      }
      return Destino::Fica;
    }

    Destino regrasPorSecao(SettingEntry& o) {
      const std::string_view fim = ultimo(o);
      const std::string grupo = o.group;
      switch (o.section) {
      // 27/12/2026 (ele): sem script e sem plugin. A central sai porque a ilha ocupa o lugar; o Niri não é o nosso;
      // os modelos de cor de fábrica seguem ligados por baixo (vestem GTK, Umbriel e Luciole), sem página
      case S::Plugins:
      case S::Hooks:
      case S::Templates:
      case S::Niri:
      case S::ControlCenter:
        return Destino::Sai;

      case S::Umbriel:
        if (grupo == "audio") {
          mover(o, S::Device, "audio");
        } else {
          mover(o, S::Launcher, "behavior");
          tecnico(o);
        }
        break;

      case S::Appearance:
        if (grupo == "theme") {
          mover(o, S::Wallpaper, "theme");
          // as cores são do papel ou fixas; paletas prontas, inspetor e afins ficam no Modo técnico
          if (o.path.empty()
              || umDe(fim, {"shell_mode", "builtin", "community_palette", "custom_palette", "terminal_colors",
                            "pure_black_dark"})) {
            tecnico(o);
          }
        } else if (grupo == "accessibility") {
          mover(o, S::Device, "accessibility");
        } else if (grupo == "borders" || grupo == "effects") {
          tecnico(o);
        }
        break;

      case S::Wallpaper:
        break;

      case S::Desktop:
        mover(o, S::Appearance, grupo);
        break;

      case S::Dock:
        // o essencial da dock vai para Personalização; o ajuste fino (raios, espaços, margens) fica no Modo técnico
        if (o.path.size() == 2
            && o.path[0] == "dock"
            && umDe(fim, {"enabled", "auto_hide", "icon_size", "position", "magnification", "show_running", "show_dots",
                          "pinned"})) {
          mover(o, S::Appearance, "dock");
        } else {
          tecnico(o);
        }
        break;

      case S::Panels:
        if (fim == "wallpaper_show_names") {
          mover(o, S::Wallpaper, "general");
        } else {
          mover(o, S::Appearance, "effects");
        }
        tecnico(o);
        break;

      case S::Launcher:
        if (grupo == "providers" || fim == "auto_paste") {
          tecnico(o);
        }
        break;

      case S::Security:
        if (grupo == "network") {
          if (fim == "telemetry_enabled") {
            mover(o, S::Security, "privacy");
          } else {
            mover(o, S::Device, "network");
          }
        }
        break;

      case S::LockScreen:
        if (grupo == "background") {
          mover(o, S::Wallpaper, "background");
        } else {
          if (grupo == "greeter") {
            return Destino::Sai; // a tela de entrada é a nossa
          }
          const bool fino = grupo == "transition";
          mover(o, S::Security, "lock-screen");
          if (fino) {
            tecnico(o);
          }
        }
        break;

      case S::Shell:
        if (grupo == "clipboard") {
          mover(o, S::Clipboard, "clipboard");
        } else if (grupo == "keyboard-layout") {
          mover(o, S::Device, "keyboard-layout");
        } else if (grupo == "window-switcher") {
          mover(o, S::Launcher, "window-switcher");
        } else if (umDe(fim, {"time_format", "date_format"})) {
          mover(o, S::Appearance, "interface");
        } else if (umDe(fim, {"readline_shortcuts", "launch_apps_as_systemd_services", "launch_apps_custom_command"})) {
          mover(o, S::Launcher, "behavior");
          tecnico(o);
        } else {
          // avatar, janela de ajustes translúcida, expandir grupos
          mover(o, S::Appearance, "interface");
          tecnico(o);
        }
        break;

      case S::Screenshot:
        mover(o, S::Clipboard, grupo);
        break;

      case S::Keybinds:
        mover(o, S::Device, "keybinds");
        tecnico(o);
        break;

      case S::Osd:
        mover(o, S::Notifications, grupo);
        if (grupo == "osd" && !umDe(fim, {"enabled", "hide_delay_ms"})) {
          tecnico(o);
        }
        break;

      case S::Notifications:
        if (grupo == "toasts") {
          if (umDe(fim, {"follow_focused_output", "monitors"})) {
            mover(o, S::Device, "displays");
          } else if (!umDe(fim, {"max_visible"})) {
            tecnico(o);
          }
        }
        break;

      case S::Calendar:
        mover(o, S::Notifications, grupo == "general" ? "calendar" : grupo);
        break;

      case S::Location:
        if (grupo == "night-light" || grupo == "monitors") {
          mover(o, S::Device, "night-light");
        } else if (grupo == "weather") {
          mover(o, S::Notifications, "weather");
        } else {
          mover(o, S::Security, "location");
        }
        break;

      case S::Services:
        if (grupo == "bluetooth") {
          mover(o, S::Device, "bluetooth");
        } else {
          mover(o, S::Device, grupo);
          if (grupo == "media") {
            tecnico(o);
          }
        }
        break;

      case S::System:
        if (grupo == "screen-time") {
          // já mora em Sistema
        } else if (grupo == "battery") {
          mover(o, S::Power, "battery");
        } else if (grupo == "monitor-polling") {
          tecnico(o);
        }
        break;

      case S::Bar:
        tecnico(o);
        break;

      case S::Power:
      case S::Device:
      case S::Clipboard:
        break;
      }
      return Destino::Fica;
    }

    // Ordem dos cartões dentro de cada seção; grupo fora da lista vem depois, na ordem em que apareceu.
    const std::unordered_map<S, std::vector<std::string_view>>& ordemDosGrupos() {
      static const std::unordered_map<S, std::vector<std::string_view>> ordem{
          {S::Device,
           {"accessibility", "brightness", "night-light", "audio", "bluetooth", "network", "displays", "keyboard-layout",
            "media", "keybinds"}},
          {S::Wallpaper,
           {"theme", "general", "directories", "automation", "transition", "background", "built-in"}},
          {S::Appearance,
           {"interface", "motion", "dock", "widgets", "screen-corners", "hot-corners", "borders", "effects"}},
          {S::Launcher,
           {"launcher", "display", "behavior", "history", "pinned-apps", "window-switcher", "providers"}},
          {S::Notifications,
           {"general", "toasts", "history", "filtering", "calendar", "calendar-reminders", "calendar-accounts",
            "weather", "osd", "kinds"}},
          {S::Clipboard, {"clipboard", "screenshot-capture", "screenshot-annotation", "screenshot-output"}},
          {S::Power, {"session-panel", "idle", "battery"}},
          {S::Security, {"lock-screen", "authentication", "privacy", "location", "network"}},
      };
      return ordem;
    }

  } // namespace

  void reorganizarAjustes(std::vector<SettingEntry>& opcoes) {
    // primeiro decide (e muda seção, grupo ou Modo técnico); depois tira o que sai
    std::vector<bool> sai(opcoes.size(), false);
    for (std::size_t i = 0; i < opcoes.size(); ++i) {
      sai[i] = regrasPorSecao(opcoes[i]) == Destino::Sai || regrasGerais(opcoes[i]) == Destino::Sai;
    }
    std::vector<SettingEntry> ficam;
    ficam.reserve(opcoes.size());
    for (std::size_t i = 0; i < opcoes.size(); ++i) {
      if (!sai[i]) {
        ficam.push_back(std::move(opcoes[i]));
      }
    }
    opcoes = std::move(ficam);

    // A tela monta um cartão a cada troca de grupo na lista; uma opção que mudou para um grupo já existente
    // criaria um cartão repetido. Ordena por seção (a ordem da lateral) e, dentro dela, por grupo.
    std::unordered_map<S, std::size_t> posSecao;
    {
      std::size_t i = 0;
      for (const auto& d : settings::settingsSectionDescriptors()) {
        posSecao.emplace(d.section, i++);
      }
    }
    std::unordered_map<std::string, std::size_t> posGrupo; // chave "seção:grupo"
    const auto chave = [](const SettingEntry& o) { return std::to_string(static_cast<int>(o.section)) + ":" + o.group; };
    for (const auto& o : opcoes) {
      const auto& preferida = ordemDosGrupos();
      std::size_t pos = 1000 + posGrupo.size(); // fora da lista: na ordem em que apareceu
      if (const auto it = preferida.find(o.section); it != preferida.end()) {
        if (const auto g = std::ranges::find(it->second, o.group); g != it->second.end()) {
          pos = static_cast<std::size_t>(std::distance(it->second.begin(), g));
        }
      }
      posGrupo.emplace(chave(o), pos);
    }
    std::ranges::stable_sort(opcoes, [&](const SettingEntry& a, const SettingEntry& b) {
      const auto sa = posSecao[a.section];
      const auto sb = posSecao[b.section];
      if (sa != sb) {
        return sa < sb;
      }
      return posGrupo[chave(a)] < posGrupo[chave(b)];
    });
  }

  std::string secaoAtual(std::string_view id) {
    static const std::unordered_map<std::string_view, std::string_view> antigas{
        {"calendar", "notifications"}, {"osd", "notifications"},  {"lock-screen", "security"},
        {"location", "security"},      {"services", "device"},     {"keybinds", "device"},
        {"screenshot", "clipboard"},   {"shell", "appearance"},    {"desktop", "appearance"},
        {"panels", "appearance"},      {"control-center", "appearance"}, {"templates", "wallpaper"},
        {"umbriel", "device"},
    };
    const auto it = antigas.find(id);
    return std::string(it != antigas.end() ? it->second : id);
  }

} // namespace norvald
