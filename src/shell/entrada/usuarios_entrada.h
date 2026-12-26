#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace norvald::entrada {

  struct Usuario {
    std::string login;
    std::string nome; // primeiro campo do GECOS; vazio = o login
  };

  // Pessoas que entram por senha: uid de gente e shell de verdade.
  class UsuariosEntrada {
  public:
    [[nodiscard]] static std::vector<Usuario> listar(const std::filesystem::path& passwd = "/etc/passwd");
  };

} // namespace norvald::entrada
