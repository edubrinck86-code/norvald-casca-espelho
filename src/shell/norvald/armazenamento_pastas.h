#pragma once

// Norvald OS (18/12/2026): onde ficam as quatro categorias da tela Armazenamento. Separado da tela para ter teste:
// o nome da pasta de Downloads/Documentos depende do idioma da conta (Downloads, Transferências...), e só o
// user-dirs.dirs diz qual é.

#include <string>
#include <string_view>

namespace norvald {

  struct PastasDaConta {
    std::string downloads;
    std::string documentos;
    std::string imagens;
    std::string motor; // trabalhos e índices do motor
    std::string cache;
  };

  class ArmazenamentoPastas {
  public:
    // texto do user-dirs.dirs → caminho da chave (ex.: "DOWNLOAD"); "" se a chave não existe ou é inválida.
    // $HOME no valor é trocado por `home`.
    [[nodiscard]] static std::string lerChave(std::string_view userDirs, std::string_view chave, std::string_view home);

    // pastas desta conta; os parâmetros existem para o teste, vazios = ambiente real
    [[nodiscard]] static PastasDaConta daConta(const std::string& home = {}, const std::string& userDirs = {},
                                               const std::string& xdgData = {}, const std::string& xdgCache = {});
  };

} // namespace norvald
