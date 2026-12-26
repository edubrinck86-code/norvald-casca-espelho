#pragma once

// Norvald OS (22/12/2026): a linha "hora · data" da ilha (pílula e espiada). Era markup com as cores do escuro
// escritas à mão: no claro a hora sumia no papel. A cor sai dos tokens, resolvida no modo do momento.

#include "shell/norvald/norvald_estilo.h"

#include <cmath>
#include <format>
#include <string>
#include <string_view>

namespace norvald::estilo {

  inline std::string hexDoPango(const ColorSpec& spec) {
    const Color c = resolveColorSpec(spec);
    const auto byte = [](float v) { return static_cast<int>(std::lround(v * 255.0F)); };
    return std::format("#{:02x}{:02x}{:02x}", byte(c.r), byte(c.g), byte(c.b));
  }

  // hora e data já escapadas para o Pango
  inline std::string linhaDaHora(std::string_view hora, std::string_view data) {
    return std::format("<span font_family=\"{0}\" weight=\"600\" foreground=\"{1}\">{4}</span>"
                       "<span foreground=\"{2}\">  \xC2\xB7  </span>"
                       "<span font_family=\"{0}\" style=\"italic\" foreground=\"{3}\">{5}</span>",
                       fonteSerifa, hexDoPango(noEscuro(rgb(0xece3d3), ColorRole::OnSurface)), hexDoPango(tinta3()),
                       hexDoPango(noEscuro(rgb(0xc3b8a6), ColorRole::OnSurfaceVariant)), hora, data);
  }

} // namespace norvald::estilo
