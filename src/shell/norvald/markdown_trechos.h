#pragma once

// Os trechos de uma linha de markdown (nv-md) viram a marcação do Pango que o ui::label entende.

#include <nv_md.hpp>

#include <string>
#include <string_view>
#include <vector>

namespace norvald {

  // cores já resolvidas ("#rrggbb"): a marcação não entende os papéis do tema
  struct MarkdownTrechos {
    std::string destaque; // ligação, [[nota]], #etiqueta
    std::string grifo;    // fundo do ==grifo==
    std::string codigo;   // fundo do `código`
    std::string mono;     // família do `código`

    [[nodiscard]] std::string marcacao(const std::vector<nv::md::Run>& trechos) const;
    [[nodiscard]] static std::string escapar(std::string_view texto);
  };

} // namespace norvald
