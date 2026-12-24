#include "shell/entrada/usuarios_entrada.h"

#include <cstdlib>
#include <fstream>

namespace norvald::entrada {

  std::vector<Usuario> UsuariosEntrada::listar(const std::filesystem::path& passwd) {
    std::vector<Usuario> usuarios;
    std::ifstream arquivo(passwd);
    std::string linha;
    while (std::getline(arquivo, linha)) {
      std::vector<std::string> c;
      for (std::size_t ini = 0;;) {
        const std::size_t fim = linha.find(':', ini);
        c.push_back(linha.substr(ini, fim == std::string::npos ? fim : fim - ini));
        if (fim == std::string::npos) {
          break;
        }
        ini = fim + 1;
      }
      if (c.size() != 7) {
        continue;
      }
      const long uid = std::strtol(c[2].c_str(), nullptr, 10);
      if (uid < 1000 || uid >= 60000 || c[6].ends_with("nologin") || c[6].ends_with("false")) {
        continue;
      }
      std::string nome = c[4].substr(0, c[4].find(','));
      usuarios.push_back({.login = c[0], .nome = nome.empty() ? c[0] : nome});
    }
    return usuarios;
  }

} // namespace norvald::entrada
