#pragma once

#include <string>
#include <vector>

namespace norvald::entrada {

  // Uma sessão gráfica lida de um .desktop de wayland-sessions.
  struct Sessao {
    std::string id;       // nome do arquivo sem .desktop (wayfire, gnome...)
    std::string nome;     // Name=
    std::string comando;  // Exec= sem os códigos %x
    std::string desktops; // DesktopNames= já separado por ':'
  };

} // namespace norvald::entrada
