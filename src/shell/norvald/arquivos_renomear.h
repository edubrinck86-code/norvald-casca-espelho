#pragma once

// 20/12/2026 (F9): renomear no lugar. Nunca sobrescreve: se o nome já existe, recusa (renameat2 NOREPLACE).

#include <filesystem>
#include <string>

namespace norvald {

  class ArquivosRenomear {
  public:
    struct Resultado {
      bool ok = false;
      std::string erro;
      std::filesystem::path novo;
    };

    // erro em pt-BR se o nome não serve; vazio se serve
    [[nodiscard]] static std::string validar(const std::string& nome);
    [[nodiscard]] static Resultado aplicar(const std::filesystem::path& caminho, const std::string& novoNome);
  };

} // namespace norvald
