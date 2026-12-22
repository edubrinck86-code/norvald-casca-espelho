#include "shell/norvald/espacos_miniatura.h"

#include <algorithm>
#include <cctype>

namespace {

  std::string minusculas(std::string s) {
    std::ranges::transform(s, s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
  }

} // namespace

std::unordered_map<std::string, norvald::MiniaturaDoEspaco>
norvald::miniaturasPorEspaco(const std::vector<WorkspaceWindowAssignment>& janelas, std::size_t maxApps) {
  std::unordered_map<std::string, MiniaturaDoEspaco> saida;
  std::unordered_map<std::string, std::vector<std::string>> vistos; // appIds já contados, por espaço
  for (const auto& j : janelas) {
    auto& m = saida[j.workspaceKey];
    ++m.janelas;
    if (j.appId.empty()) {
      continue;
    }
    const std::string chave = minusculas(j.appId);
    auto& jaVistos = vistos[j.workspaceKey];
    if (std::ranges::find(jaVistos, chave) != jaVistos.end()) {
      continue;
    }
    jaVistos.push_back(chave);
    if (m.apps.size() < maxApps) {
      m.apps.push_back({j.appId, j.iconName});
    } else {
      ++m.appsAlemDoLimite;
    }
  }
  return saida;
}

std::string norvald::textoJanelas(int janelas) {
  if (janelas <= 0) {
    return "vazio";
  }
  return janelas == 1 ? "1 janela" : std::to_string(janelas) + " janelas";
}
