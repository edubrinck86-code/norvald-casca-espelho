#pragma once

// 26/12/2026 (ele: "a prateleira pode ser também a página de downloads"): o que chegou por último na pasta Downloads,
// junto com as capturas de tela. Só lê nomes, tamanhos e datas.

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace norvald {

  struct ItemRecente {
    std::filesystem::path caminho;
    std::string nome;
    std::uintmax_t tamanho = 0;
    std::chrono::system_clock::time_point quando;
    bool baixando = false; // o navegador ainda escreve; quanto falta ele não conta para fora
    bool captura = false;
    bool operator==(const ItemRecente&) const = default;
  };

  // os que ainda baixam primeiro, depois do mais novo para o mais velho
  std::vector<ItemRecente> itensRecentes(const std::filesystem::path& downloads, const std::filesystem::path& imagens,
                                         std::size_t quantos);

  // "agora", "há 3 min", "há 2 h", "ontem", "14/12"
  std::string haQuanto(std::chrono::system_clock::time_point quando, std::chrono::system_clock::time_point agora);
  std::string tamanhoCurto(std::uintmax_t bytes); // "12 MB"

} // namespace norvald
