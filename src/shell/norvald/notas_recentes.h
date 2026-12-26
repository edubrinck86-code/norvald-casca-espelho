#pragma once

// 25/12/2026 (ele: "não preciso escrever na ilha, escreve na nota"): a ilha só reflete as notas do app Notas, que são
// arquivos .md em Documentos/Notas. Aqui só se lê: a mais nova primeiro, com o nome e a primeira linha de texto.

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace norvald {

  struct NotaRecente {
    std::string titulo; // o nome do arquivo, como o Notas mostra
    std::string trecho; // primeira linha de texto que não repete o título; vazia se não há
  };

  std::filesystem::path pastaDasNotas(); // NORVALD_NOTAS, ou Notas dentro da pasta de documentos do sistema
  std::string primeiraLinhaDaNota(std::string_view markdown, std::string_view titulo);
  std::vector<NotaRecente> notasRecentes(const std::filesystem::path& pasta, std::size_t quantas);

} // namespace norvald
