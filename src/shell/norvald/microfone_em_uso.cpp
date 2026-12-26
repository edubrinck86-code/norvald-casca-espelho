#include "shell/norvald/microfone_em_uso.h"

#include <algorithm>

namespace norvald {

  std::vector<std::string> appsGravandoMicrofone(const std::vector<FluxoCaptura>& fluxos) {
    std::vector<std::string> apps;
    for (const auto& f : fluxos) {
      // fluxo sem nome é interno do grafo (filtro, loopback); o PipeWireService já descarta, repetimos por segurança
      if (f.ehMicrofone && !f.app.empty()) {
        apps.push_back(f.app);
      }
    }
    std::ranges::sort(apps);
    apps.erase(std::ranges::unique(apps).begin(), apps.end());
    return apps;
  }

  bool microfoneEmUso(const std::vector<FluxoCaptura>& fluxos) { return !appsGravandoMicrofone(fluxos).empty(); }

  std::string dicaMicrofone(const std::vector<FluxoCaptura>& fluxos) {
    const auto apps = appsGravandoMicrofone(fluxos);
    if (apps.empty()) {
      return {};
    }
    std::string texto = "Microfone em uso por ";
    for (std::size_t i = 0; i < apps.size(); ++i) {
      texto += (i == 0 ? "" : ", ") + apps[i];
    }
    return texto;
  }

} // namespace norvald
