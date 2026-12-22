#pragma once

// Norvald OS (18/12/2026): a tecla de captura. Uma tecla só, no [command] do wayfire.ini (binding_captura e
// command_captura), que chama o serviço de captura da casca (noctalia msg screenshot-*). O modo (região, janela, tela
// inteira) é o comando que a tecla chama, então ler o ini basta para saber os dois. O que acontece depois (copiar
// sozinho, prévia) é config da casca, não do atalho.

#include <optional>
#include <string>
#include <string_view>
#include <vector>

class WayfireIni;

namespace norvald::captura {

  enum class Modo { Regiao, Janela, TelaInteira };

  struct Tecla {
    std::string combo;  // texto do wayfire.ini
    std::string rotulo; // o que a pessoa lê
  };

  struct Atalho {
    Modo modo = Modo::Regiao;
    std::string combo; // vazio = sem atalho gravado
  };

  [[nodiscard]] const char* rotuloModo(Modo m);
  // o comando que o Wayfire roda: sh -c '$HOME/.local/bin/noctalia msg screenshot-region'
  [[nodiscard]] std::string comandoDoModo(Modo m);
  [[nodiscard]] std::optional<Modo> modoDoComando(std::string_view comando);

  // Só Print (teclado externo). No Mac, Cmd+Shift+3/4/5 são do sistema, fora desta tecla
  [[nodiscard]] const std::vector<Tecla>& teclasOferecidas();
  // mesma combinação em outra ordem ou caixa conta como a mesma
  [[nodiscard]] bool mesmoCombo(std::string_view a, std::string_view b);

  [[nodiscard]] Atalho lerAtalho(const WayfireIni& ini);
  // grava as duas chaves; false se o ini não pôde ser escrito
  bool gravarAtalho(WayfireIni& ini, const Atalho& a);

} // namespace norvald::captura
