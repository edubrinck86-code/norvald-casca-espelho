#pragma once

#include <filesystem>
#include <string>

namespace norvald::entrada {

  // Cores e papel de parede da entrada. O usuário _greetd não lê a pasta da pessoa: o instalador copia para cá.
  class AparenciaEntrada {
  public:
    // aplica a paleta da instalação com o recado da pessoa por cima, se houver; devolve o fundo ("" = só a cor do tema)
    static std::string aplicar(const std::filesystem::path& pasta, const std::filesystem::path& pastaDaPessoa);
  };

} // namespace norvald::entrada
