#pragma once

// Norvald: o que a pessoa guardou na prateleira. Fica no estado do Noctalia (prateleira.json), só os caminhos, até ela tirar.

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace norvald {

  class PrateleiraLista {
  public:
    static std::vector<std::string> ler();
    static void gravar(const std::vector<std::string>& itens);
    // devolve false se já estava lá
    static bool guardar(const std::string& caminho);
    static void tirar(const std::string& caminho);
  };

  // pasta da conta como o sistema a chama ("XDG_DOWNLOAD_DIR"); sem registro, a de reserva dentro da pasta pessoal
  std::filesystem::path pastaDaConta(std::string_view chave, std::string_view reserva);

  // "PDF", "XLSX": o que vai escrito na ficha do arquivo
  std::string tipoDoArquivo(const std::filesystem::path& arquivo);

  // "file:///pasta/nome%20com%20espaço", como os apps esperam ao colar um arquivo
  std::string enderecoDoArquivo(const std::filesystem::path& arquivo);

} // namespace norvald
