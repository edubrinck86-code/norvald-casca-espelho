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

  constexpr std::size_t kMaximo = 6;
  std::vector<std::string>& passagem() {
    static std::vector<std::string> v;
    return v;
  }
} // namespace

namespace norvald::prateleira {

  void guardar(const std::string& caminho, bool recortado) {
    if (caminho.empty()) {
      return;
    }
    std::erase(passagem(), caminho);
    passagem().insert(passagem().begin(), caminho);
    // o recortado nunca cai da lista: sumir sem colar pareceria perda
    for (std::size_t i = passagem().size(); passagem().size() > kMaximo && i-- > 1;) {
      if (!conjunto().contains(passagem()[i])) passagem().erase(passagem().begin() + static_cast<std::ptrdiff_t>(i));
    }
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
    std::erase_if(passagem(), [](const std::string& c) { return conjunto().contains(c); });
    PrateleiraLista::gravar(itens);
    conjunto().clear();
    if (auto& g = ganchoPrateleira(); g) {
      g(false);
    }
  }

  bool ehRecortado(const std::string& caminho) { return conjunto().contains(caminho); }

  void esquecer(const std::string& caminho) {
    conjunto().erase(caminho);
    std::erase(passagem(), caminho);
  }

  const std::vector<std::string>& emTransito() { return passagem(); }

  std::function<void(bool)>& ganchoPrateleira() {
    static std::function<void(bool)> g;
    return g;
  }

} // namespace norvald::prateleira
