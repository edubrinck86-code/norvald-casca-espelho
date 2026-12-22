#pragma once

#include <filesystem>
#include <string>

namespace norvald::entrada {

  // Cores e papel de parede da entrada. O usuário _greetd não lê a pasta da pessoa: o instalador copia para cá.
  class AparenciaEntrada {
  public:
    // aplica paleta.json + aparencia.ini da pasta; devolve o caminho do fundo ("" = só a cor do tema)
    static std::string aplicar(const std::filesystem::path& pasta);
  };

} // namespace norvald::entrada
