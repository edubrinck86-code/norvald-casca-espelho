#include "shell/norvald/tarefas_memoria.h"

#include <algorithm>
#include <format>

namespace norvald::tarefas {
  namespace {

    std::vector<Tarefa*> irmas(std::vector<Tarefa>& todas, const Tarefa& de) {
      std::vector<Tarefa*> out;
      for (auto& t : todas) {
        if (t.listaId == de.listaId && t.pai == de.pai && !t.feita) out.push_back(&t);
      }
      std::ranges::stable_sort(out, {}, [](const Tarefa* t) { return t->posicao; });
      return out;
    }

    void numerar(const std::vector<Tarefa*>& ordem) {
      for (std::size_t i = 0; i < ordem.size(); ++i) ordem[i]->posicao = std::format("{:020}", i + 1);
    }

  } // namespace

  Tarefa* achar(std::vector<Tarefa>& todas, std::string_view id) {
    if (id.empty()) return nullptr;
    const auto it = std::ranges::find(todas, id, &Tarefa::id);
    return it == todas.end() ? nullptr : &*it;
  }

  std::vector<Tarefa> retirar(std::vector<Tarefa>& todas, std::string_view id) {
    std::vector<Tarefa> fora;
    const std::string alvo(id); // id pode apontar para dentro do próprio vetor
    if (const Tarefa* t = achar(todas, alvo); t != nullptr) {
      fora.push_back(*t);
    } else {
      return fora;
    }
    for (const auto& t : todas) {
      if (t.pai == alvo) fora.push_back(t);
    }
    std::erase_if(todas, [&](const Tarefa& t) { return t.id == alvo || t.pai == alvo; });
    return fora;
  }

  void devolver(std::vector<Tarefa>& todas, std::vector<Tarefa> retiradas) {
    for (auto& t : retiradas) {
      if (achar(todas, t.id) == nullptr) todas.push_back(std::move(t));
    }
  }

  void inserirNoTopo(std::vector<Tarefa>& todas, Tarefa nova) {
    // "" ordena antes de qualquer posição; numera de novo para as próximas entradas também irem ao topo
    nova.posicao.clear();
    todas.insert(todas.begin(), std::move(nova));
    numerar(irmas(todas, todas.front()));
  }

  void trocarDeLista(std::vector<Tarefa>& todas, std::string_view id, const ListaDeTarefas& destino) {
    const std::string alvo(id);
    Tarefa* t = achar(todas, alvo);
    if (t == nullptr || t->listaId == destino.id) return;
    t->pai.clear();
    for (auto& f : todas) {
      if (f.id == alvo || f.pai == alvo) {
        f.listaId = destino.id;
        f.lista = destino.nome;
      }
    }
    t->posicao.clear();
    numerar(irmas(todas, *t));
  }

  std::optional<std::string> reordenar(std::vector<Tarefa>& todas, std::string_view id, int passo) {
    const Tarefa* t = achar(todas, id);
    if (t == nullptr || t->feita) return std::nullopt;
    auto ordem = irmas(todas, *t);
    const auto it = std::ranges::find(ordem, t);
    const auto i = static_cast<int>(it - ordem.begin());
    const int j = i + passo;
    if (it == ordem.end() || j < 0 || j >= static_cast<int>(ordem.size())) return std::nullopt;
    std::swap(ordem[static_cast<std::size_t>(i)], ordem[static_cast<std::size_t>(j)]);
    numerar(ordem);
    return j == 0 ? std::string{} : ordem[static_cast<std::size_t>(j - 1)]->id;
  }

} // namespace norvald::tarefas
