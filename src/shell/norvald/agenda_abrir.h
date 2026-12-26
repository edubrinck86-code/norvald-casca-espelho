#pragma once

// Norvald OS: como o resto da casca pede a janela da Agenda numa data ("AAAA-MM-DD"; vazia = onde estava).
// A Application liga isto à janela.

#include <functional>
#include <string>

namespace norvald {

  inline std::function<void(const std::string&)>& abrirNaAgenda() {
    static std::function<void(const std::string&)> fn;
    return fn;
  }

} // namespace norvald
