#pragma once

// O que a lista do cofre conhece: rótulo e atributos públicos. O segredo nunca entra aqui.

#include <map>
#include <string>
#include <vector>

namespace norvald {

  struct CofreItem {
    std::string caminho;
    std::string rotulo;
    std::map<std::string, std::string> atributos;
  };

  struct CofreColecao {
    std::string caminho;
    std::string rotulo;
    bool trancada = true;
    bool padrao = false;
    std::vector<CofreItem> itens;
  };

} // namespace norvald
