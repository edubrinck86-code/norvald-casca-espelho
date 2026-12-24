#include "shell/norvald/prateleira_transito.h"

#include "shell/norvald/prateleira_lista.h"

#include <algorithm>
#include <set>

namespace {
  // só em memória: recortar não apaga nada até colar; reiniciar a casca desfaz o recorte (o arquivo nunca saiu do lugar)
  std::set<std::string>& conjunto() {
    static std::set<std::string> c;
    return c;
  }
} // namespace

namespace norvald::prateleira {

  void guardar(const std::string& caminho, bool recortado) {
    if (caminho.empty()) {
      return;
    }
    PrateleiraLista::guardar(caminho);
    // Cmd+C em quem estava recortado desfaz o recorte (como no protótipo)
    if (recortado) {
      conjunto().insert(caminho);
    } else {
      conjunto().erase(caminho);
    }
    if (auto& g = ganchoPrateleira(); g) {
      g(true);
    }
  }

  std::vector<std::string> recortados() { return {conjunto().begin(), conjunto().end()}; }

  void soltarRecortados() {
    if (conjunto().empty()) {
      return;
    }
    auto itens = PrateleiraLista::ler();
    std::erase_if(itens, [](const std::string& c) { return conjunto().contains(c); });
    PrateleiraLista::gravar(itens);
    conjunto().clear();
    if (auto& g = ganchoPrateleira(); g) {
      g(false);
    }
  }

  bool ehRecortado(const std::string& caminho) { return conjunto().contains(caminho); }

  void esquecer(const std::string& caminho) { conjunto().erase(caminho); }

  std::function<void(bool)>& ganchoPrateleira() {
    static std::function<void(bool)> g;
    return g;
  }

} // namespace norvald::prateleira
