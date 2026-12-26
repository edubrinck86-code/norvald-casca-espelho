#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace shell::dock {

  struct RecenteEspiada {
    std::string caminho; // caminho absoluto, já decodificado de file://
    std::string nome;    // último componente
  };

  enum class FiltroRecentes : unsigned char {
    Tudo,       // Arquivos: pastas e arquivos
    Documentos, // Leitor: só PDF, texto, markdown, epub e office
  };

  // Lê o texto de recently-used.xbel (freedesktop) e devolve os mais recentes primeiro, sem pastas quando o filtro
  // é Documentos, sem repetidos e no máximo `maximo`. Não toca no disco: quem chama confere se o caminho existe.
  [[nodiscard]] std::vector<RecenteEspiada>
  recentesDoXbel(std::string_view xbel, FiltroRecentes filtro, std::size_t maximo);

  // Quais apps do dock mostram recentes (nenhum além de Arquivos e Leitor): nullopt-like via bool.
  [[nodiscard]] bool appTemRecentes(std::string_view appIdLower, FiltroRecentes& filtroSaida);

  // Lê ~/.local/share/recently-used.xbel (ou $XDG_DATA_HOME) e descarta o que não existe mais.
  [[nodiscard]] std::vector<RecenteEspiada> carregarRecentes(FiltroRecentes filtro, std::size_t maximo);

} // namespace shell::dock
