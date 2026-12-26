#include "shell/norvald/claude_cota.h"

#include <regex>

namespace norvald::cota {

  std::optional<Janela> lerLinha(const std::string& rotulo) {
    // "<nome>: <n>%" e, opcional, " · reinicia em <quando>" (o separador é o ponto do meio, U+00B7)
    static const std::regex kLinha(R"(^\s*(.+?):\s*(\d{1,3})\s*%\s*(?:\xC2\xB7\s*(?:reinicia|renova)\s+em\s+(.+?))?\s*$)");
    std::smatch m;
    if (!std::regex_match(rotulo, m, kLinha)) {
      return std::nullopt;
    }
    Janela j;
    j.nome = m[1].str();
    j.porcento = std::min(100, std::stoi(m[2].str()));
    j.renova = m[3].matched ? m[3].str() : std::string{};
    return j;
  }

  std::vector<Janela> ler(const std::vector<std::string>& rotulos) {
    std::vector<Janela> out;
    for (const auto& r : rotulos) {
      if (auto j = lerLinha(r); j.has_value()) {
        out.push_back(std::move(*j));
      }
    }
    return out;
  }

} // namespace norvald::cota
