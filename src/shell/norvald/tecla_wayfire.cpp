#include "shell/norvald/tecla_wayfire.h"

#include "core/input/key_modifiers.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <vector>
#include <xkbcommon/xkbcommon-keysyms.h>

namespace norvald::wayfire {

  namespace {

    struct Tecla {
      std::uint32_t sym; // 0 = só aparece no texto (teclas de mídia), nunca vem do gravador
      const char* nome;  // evdev
      const char* rotulo;
    };

    constexpr Tecla kTeclas[] = {
        {XKB_KEY_Left, "KEY_LEFT", "←"},
        {XKB_KEY_Right, "KEY_RIGHT", "→"},
        {XKB_KEY_Up, "KEY_UP", "↑"},
        {XKB_KEY_Down, "KEY_DOWN", "↓"},
        {XKB_KEY_Tab, "KEY_TAB", "Tab"},
        {XKB_KEY_ISO_Left_Tab, "KEY_TAB", "Tab"}, // Shift+Tab chega assim
        {XKB_KEY_space, "KEY_SPACE", "Espaço"},
        {XKB_KEY_Return, "KEY_ENTER", "Enter"},
        {XKB_KEY_Escape, "KEY_ESC", "Esc"},
        {XKB_KEY_BackSpace, "KEY_BACKSPACE", "Apagar"},
        {XKB_KEY_Delete, "KEY_DELETE", "Delete"},
        {XKB_KEY_Home, "KEY_HOME", "Home"},
        {XKB_KEY_End, "KEY_END", "End"},
        {XKB_KEY_Page_Up, "KEY_PAGEUP", "Page Up"},
        {XKB_KEY_Page_Down, "KEY_PAGEDOWN", "Page Down"},
        {XKB_KEY_Print, "KEY_PRINT", "Print"},
        {XKB_KEY_bracketleft, "KEY_LEFTBRACE", "["},
        {XKB_KEY_bracketright, "KEY_RIGHTBRACE", "]"},
        {XKB_KEY_minus, "KEY_MINUS", "-"},
        {XKB_KEY_equal, "KEY_EQUAL", "="},
        {XKB_KEY_comma, "KEY_COMMA", ","},
        {XKB_KEY_period, "KEY_DOT", "."},
        {XKB_KEY_slash, "KEY_SLASH", "/"},
        {XKB_KEY_semicolon, "KEY_SEMICOLON", ";"},
        {XKB_KEY_apostrophe, "KEY_APOSTROPHE", "'"},
        {XKB_KEY_backslash, "KEY_BACKSLASH", "\\"},
        {XKB_KEY_grave, "KEY_GRAVE", "`"},
        {0, "KEY_VOLUMEUP", "Volume +"},
        {0, "KEY_VOLUMEDOWN", "Volume -"},
        {0, "KEY_MUTE", "Mudo"},
        {0, "KEY_BRIGHTNESSUP", "Brilho +"},
        {0, "KEY_BRIGHTNESSDOWN", "Brilho -"},
    };

    struct Combo {
      std::uint32_t mods = 0;
      std::string tecla; // "KEY_X"
    };

    std::string minusculas(std::string_view s) {
      std::string o(s);
      std::ranges::transform(o, o.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
      return o;
    }

    // O Wayfire aceita várias alternativas num activator ("<super> KEY_TAB | swipe up 3"). Só as de teclado entram
    // aqui; gesto e botão não são tecla. (20/12/2026: a barra recusava "Lançador" e "Ver todos os espaços".)
    std::optional<Combo> lerUma(std::string_view texto) {
      Combo c;
      std::size_t i = 0;
      while (i < texto.size()) {
        while (i < texto.size() && std::isspace(static_cast<unsigned char>(texto[i])) != 0) {
          ++i;
        }
        const std::size_t ini = i;
        while (i < texto.size() && std::isspace(static_cast<unsigned char>(texto[i])) == 0) {
          ++i;
        }
        if (i == ini) {
          break;
        }
        const std::string t = minusculas(texto.substr(ini, i - ini));
        if (t == "<super>") {
          c.mods |= KeyMod::Super;
        } else if (t == "<ctrl>") {
          c.mods |= KeyMod::Ctrl;
        } else if (t == "<alt>") {
          c.mods |= KeyMod::Alt;
        } else if (t == "<shift>") {
          c.mods |= KeyMod::Shift;
        } else if (t.starts_with("key_") && c.tecla.empty()) {
          std::string up = t;
          std::ranges::transform(up, up.begin(), [](unsigned char ch) { return static_cast<char>(std::toupper(ch)); });
          c.tecla = up;
        } else {
          return std::nullopt; // "disabled", "<win>", duas teclas, lixo
        }
      }
      if (c.tecla.empty()) {
        return std::nullopt;
      }
      return c;
    }

    std::vector<std::string_view> alternativas(std::string_view texto) {
      std::vector<std::string_view> r;
      std::size_t ini = 0;
      while (ini <= texto.size()) {
        const std::size_t fim = texto.find('|', ini);
        r.push_back(texto.substr(ini, fim == std::string_view::npos ? std::string_view::npos : fim - ini));
        if (fim == std::string_view::npos) {
          break;
        }
        ini = fim + 1;
      }
      return r;
    }

    // a primeira alternativa que é tecla
    std::optional<Combo> ler(std::string_view texto) {
      for (const auto alt : alternativas(texto)) {
        if (auto c = lerUma(alt)) {
          return c;
        }
      }
      return std::nullopt;
    }

    std::string montar(const Combo& c) {
      std::string o;
      if ((c.mods & KeyMod::Super) != 0) o += "<super> ";
      if ((c.mods & KeyMod::Ctrl) != 0) o += "<ctrl> ";
      if ((c.mods & KeyMod::Alt) != 0) o += "<alt> ";
      if ((c.mods & KeyMod::Shift) != 0) o += "<shift> ";
      return o + c.tecla;
    }

    // letras, dígitos e F1..F12 seguem uma regra; o resto vem da tabela
    std::optional<std::string> nomeDaTecla(std::uint32_t sym) {
      if (sym >= XKB_KEY_A && sym <= XKB_KEY_Z) {
        sym = sym - XKB_KEY_A + XKB_KEY_a; // Shift+letra chega maiúscula
      }
      if (sym >= XKB_KEY_a && sym <= XKB_KEY_z) {
        return std::string("KEY_") + static_cast<char>('A' + (sym - XKB_KEY_a));
      }
      if (sym >= XKB_KEY_0 && sym <= XKB_KEY_9) {
        return std::string("KEY_") + static_cast<char>('0' + (sym - XKB_KEY_0));
      }
      if (sym >= XKB_KEY_F1 && sym <= XKB_KEY_F12) {
        return "KEY_F" + std::to_string(sym - XKB_KEY_F1 + 1);
      }
      for (const auto& t : kTeclas) {
        if (t.sym != 0 && t.sym == sym) {
          return t.nome;
        }
      }
      return std::nullopt;
    }

    std::string rotuloDaTecla(const std::string& nome) {
      for (const auto& t : kTeclas) {
        if (nome == t.nome) {
          return t.rotulo;
        }
      }
      return nome.substr(4); // KEY_A -> A, KEY_F5 -> F5
    }

  } // namespace

  std::optional<std::string> comboDeAcorde(const KeyChord& acorde) {
    const auto nome = nomeDaTecla(acorde.sym);
    if (!nome) {
      return std::nullopt;
    }
    return montar({.mods = acorde.modifiers & (KeyMod::Super | KeyMod::Ctrl | KeyMod::Alt | KeyMod::Shift),
                   .tecla = *nome});
  }

  std::optional<KeyChord> acordeDeCombo(std::string_view combo) {
    const auto c = ler(combo);
    if (!c) {
      return std::nullopt;
    }
    const std::string& n = c->tecla;
    std::uint32_t sym = 0;
    if (n.size() == 5 && n[4] >= 'A' && n[4] <= 'Z') {
      sym = XKB_KEY_a + static_cast<std::uint32_t>(n[4] - 'A');
    } else if (n.size() == 5 && n[4] >= '0' && n[4] <= '9') {
      sym = XKB_KEY_0 + static_cast<std::uint32_t>(n[4] - '0');
    } else if (n.size() >= 6 && n[4] == 'F' && std::isdigit(static_cast<unsigned char>(n[5])) != 0) {
      const int k = std::stoi(n.substr(5));
      if (k >= 1 && k <= 12) {
        sym = XKB_KEY_F1 + static_cast<std::uint32_t>(k - 1);
      }
    } else {
      for (const auto& t : kTeclas) {
        if (t.sym != 0 && n == t.nome) {
          sym = t.sym;
          break;
        }
      }
    }
    if (sym == 0) {
      return std::nullopt;
    }
    return KeyChord{.sym = sym, .modifiers = c->mods};
  }

  std::string normalizar(std::string_view combo) {
    const auto c = ler(combo);
    return c ? montar(*c) : std::string{};
  }

  std::string legivel(std::string_view combo) {
    const auto c = ler(combo);
    if (!c) {
      return "Sem atalho";
    }
    std::string o;
    if ((c->mods & KeyMod::Super) != 0) o += "Super+";
    if ((c->mods & KeyMod::Ctrl) != 0) o += "Ctrl+";
    if ((c->mods & KeyMod::Alt) != 0) o += "Alt+";
    if ((c->mods & KeyMod::Shift) != 0) o += "Shift+";
    return o + rotuloDaTecla(c->tecla);
  }

  bool contem(std::string_view valor, std::string_view esperado) {
    const std::string alvo = normalizar(esperado);
    if (alvo.empty()) {
      return false;
    }
    for (const auto alt : alternativas(valor)) {
      if (const auto c = lerUma(alt); c && montar(*c) == alvo) {
        return true;
      }
    }
    return false;
  }

  bool temModificador(std::string_view combo) {
    const auto c = ler(combo);
    return c && c->mods != 0;
  }

} // namespace norvald::wayfire
