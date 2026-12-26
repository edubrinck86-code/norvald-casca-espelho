#pragma once

// Norvald OS: a cor de agenda vem do Google e pode ser qualquer uma. Aqui ela ganha contraste (WCAG) com o
// texto por cima e com o vidro por baixo, no escuro e no claro.

#include "ui/palette.h"

#include <string_view>

namespace norvald::agenda {

  [[nodiscard]] Color corDaAgenda(std::string_view hex, Color reserva) noexcept;
  [[nodiscard]] double contraste(Color a, Color b) noexcept;
  // Mistura com branco ou preto até dar o contraste pedido com o fundo (sem mexer se já dá).
  [[nodiscard]] Color comContraste(Color cor, Color fundo, double minimo = 3.0) noexcept;
  // Tinta que se lê sobre a cor: a clara ou a escura, a que contrastar mais.
  [[nodiscard]] Color tintaSobre(Color cor, Color clara, Color escura) noexcept;

} // namespace norvald::agenda
