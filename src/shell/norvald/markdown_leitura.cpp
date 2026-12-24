#include "shell/norvald/markdown_leitura.h"

#include <algorithm>
#include <cctype>
#include <fstream>

namespace norvald {

  bool MarkdownLeitura::ehMarkdown(const std::filesystem::path& arquivo) {
    std::string ext = arquivo.extension().string();
    std::ranges::transform(ext, ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext == ".md" || ext == ".markdown";
  }

  MarkdownLeitura MarkdownLeitura::de(const std::filesystem::path& arquivo, std::size_t teto) {
    MarkdownLeitura lido;
    std::error_code ec;
    if (!std::filesystem::is_regular_file(arquivo, ec)) return lido; // um FIFO travaria a leitura
    std::ifstream in(arquivo, std::ios::binary);
    std::string s(teto + 1, '\0');
    in.read(s.data(), static_cast<std::streamsize>(s.size()));
    s.resize(static_cast<std::size_t>(std::max<std::streamsize>(0, in.gcount())));
    if (s.size() > teto) {
      lido.cortado = true;
      s.resize(teto);
      // corta em linha inteira; linha única gigante: ao menos não parte um caractere
      if (const auto fim = s.rfind('\n'); fim != std::string::npos && fim > teto / 2) {
        s.resize(fim + 1);
      } else {
        while (!s.empty() && (static_cast<unsigned char>(s.back()) & 0xC0) == 0x80) s.pop_back();
        if (!s.empty() && (static_cast<unsigned char>(s.back()) & 0xC0) == 0xC0) s.pop_back();
      }
    }
    lido.texto = std::move(s);
    return lido;
  }

} // namespace norvald
