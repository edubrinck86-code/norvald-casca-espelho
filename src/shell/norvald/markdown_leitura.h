#pragma once

// Olhada rápida: lê o começo de um arquivo markdown. Teto para um arquivo grande não travar a janela.

#include <cstddef>
#include <filesystem>
#include <string>

namespace norvald {

  struct MarkdownLeitura {
    static constexpr std::size_t kTeto = 64 * 1024;

    std::string texto;
    bool cortado = false; // o arquivo continua depois do que foi lido

    [[nodiscard]] static bool ehMarkdown(const std::filesystem::path& arquivo);
    [[nodiscard]] static MarkdownLeitura de(const std::filesystem::path& arquivo, std::size_t teto = kTeto);
  };

} // namespace norvald
