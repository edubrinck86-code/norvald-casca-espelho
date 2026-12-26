#include "shell/norvald/captura_atalho.h"

#include "shell/norvald/wayfire_ini.h"

#include <algorithm>
#include <cctype>
#include <sstream>

namespace norvald::captura {

  namespace {

    constexpr const char* kSecao = "command";
    constexpr const char* kBinding = "binding_captura";
    constexpr const char* kComando = "command_captura";

    const char* nomeNoComando(Modo m) {
      switch (m) {
      case Modo::Regiao: return "screenshot-region";
      case Modo::Janela: return "screenshot-window";
      case Modo::TelaInteira: return "screenshot-fullscreen";
      }
      return "screenshot-region";
    }

    std::vector<std::string> pecas(std::string_view combo) {
      std::vector<std::string> out;
      std::istringstream in{std::string(combo)};
      std::string t;
      while (in >> t) {
        std::ranges::transform(t, t.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        out.push_back(t);
      }
      std::ranges::sort(out);
      return out;
    }

  } // namespace

  const char* rotuloModo(Modo m) {
    switch (m) {
    case Modo::Regiao: return "Região";
    case Modo::Janela: return "Janela";
    case Modo::TelaInteira: return "Tela inteira";
    }
    return "Região";
  }

  std::string comandoDoModo(Modo m) {
    return std::string("sh -c '$HOME/.local/bin/noctalia msg ") + nomeNoComando(m) + "'";
  }

  std::optional<Modo> modoDoComando(std::string_view comando) {
    for (const Modo m : {Modo::Regiao, Modo::Janela, Modo::TelaInteira}) {
      if (comando.find(nomeNoComando(m)) != std::string_view::npos) {
        return m;
      }
    }
    return std::nullopt;
  }

  const std::vector<Tecla>& teclasOferecidas() {
    // 20/12/2026: Cmd+Shift+3/4/5 agora são fixos do sistema (binding_captura_tela/regiao/opcoes); oferecer
    // Shift+Super+4 aqui duplicaria o binding e a captura dispararia duas vezes.
    static const std::vector<Tecla> t{{"KEY_PRINT", "Print"}};
    return t;
  }

  bool mesmoCombo(std::string_view a, std::string_view b) { return pecas(a) == pecas(b); }

  Atalho lerAtalho(const WayfireIni& ini) {
    Atalho a;
    if (const auto c = ini.ler(kSecao, kComando)) {
      if (const auto m = modoDoComando(*c)) {
        a.modo = *m;
      }
    }
    if (const auto b = ini.ler(kSecao, kBinding)) {
      a.combo = *b;
    }
    return a;
  }

  bool gravarAtalho(WayfireIni& ini, const Atalho& a) {
    return ini.gravar(kSecao, kComando, comandoDoModo(a.modo)) && ini.gravar(kSecao, kBinding, a.combo);
  }

} // namespace norvald::captura
