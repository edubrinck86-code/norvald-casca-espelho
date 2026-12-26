#pragma once

// Norvald OS (21/12/2026, UX v4, frente U9): o botão do protótipo v4. Principal em cobre; ao concluir vira
// verde-escuro (#3d6b48, .btn.pri.ok); o secundário segue o contorno de norvald_paletas.

#include "ui/controls/button.h"

namespace norvald::efeito {

  [[nodiscard]] Button::ButtonPalette paletaBotao(bool principal, bool concluido = false);

} // namespace norvald::efeito
