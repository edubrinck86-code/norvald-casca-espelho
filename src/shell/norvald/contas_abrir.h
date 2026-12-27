#pragma once

// Norvald OS: como a Agenda manda a pessoa às Contas, sem saber se quem as mostra é a Central ou o app Cofre.

#include <functional>

namespace norvald {

  inline std::function<void()>& abrirContas() {
    static std::function<void()> fn;
    return fn;
  }

} // namespace norvald
