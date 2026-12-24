#include "shell/norvald/tarefas_visoes.h"

#include "shell/norvald/tarefas_datas.h"
#include "shell/norvald/tarefas_frase.h"
#include "shell/norvald/tarefas_marcas.h"

#include <algorithm>
#include <map>
#include <set>
#include <tuple>

namespace norvald::tarefas {
  namespace {

    template <typename Filtro> Lista abertas(const std::vector<Tarefa>& todas, Filtro filtro) {
      Lista out;
      for (const auto& t : todas) {
        if (!t.feita && filtro(t)) out.push_back(&t);
      }
      return out;
    }

    // sem hora vai para o fim do dia
    std::tuple<int, std::string, std::string> urgencia(const Tarefa& t) {
      const Marcas m = lerMarcas(t.notas);
      return {m.prioridade, m.hora.empty() ? "99" : m.hora, t.posicao};
    }

    void porUrgencia(Lista& l) {
      std::ranges::stable_sort(l, [](const Tarefa* a, const Tarefa* b) { return urgencia(*a) < urgencia(*b); });
    }

  } // namespace

  Hoje visaoHoje(const std::vector<Tarefa>& todas, std::string_view hoje) {
    Hoje h;
    h.atrasadas = abertas(todas, [&](const Tarefa& t) { return !t.vence.empty() && t.vence < hoje; });
    h.doDia = abertas(todas, [&](const Tarefa& t) { return t.vence == hoje; });
    porUrgencia(h.atrasadas);
    std::ranges::stable_sort(h.atrasadas, {}, [](const Tarefa* t) { return t->vence; });
    porUrgencia(h.doDia);
    return h;
  }

  std::vector<Dia> visaoProximos(const std::vector<Tarefa>& todas, std::string_view de, int dias) {
    std::vector<Dia> out;
    for (int i = 0; i < dias; ++i) {
      Dia d{somarDias(de, i), {}};
      d.tarefas = abertas(todas, [&](const Tarefa& t) { return t.vence == d.iso; });
      porUrgencia(d.tarefas);
      out.push_back(std::move(d));
    }
    return out;
  }

  Lista visaoLista(const std::vector<Tarefa>& todas, std::string_view listaId) {
    Lista l = abertas(todas, [&](const Tarefa& t) { return t.listaId == listaId; });
    std::ranges::stable_sort(l, {}, [](const Tarefa* t) { return t->posicao; });
    std::set<std::string_view> ids;
    for (const auto* t : l) ids.insert(t->id);
    Lista out;
    for (const auto* t : l) {
      // subtarefa cuja mãe já foi concluída aparece solta, em vez de sumir
      if (!t->pai.empty() && ids.contains(t->pai)) continue;
      out.push_back(t);
      for (const auto* f : l) {
        if (!t->id.empty() && f->pai == t->id) out.push_back(f);
      }
    }
    return out;
  }

  Lista visaoEtiqueta(const std::vector<Tarefa>& todas, std::string_view etiqueta) {
    Lista l = abertas(todas, [&](const Tarefa& t) {
      const auto e = lerMarcas(t.notas).etiquetas;
      return std::ranges::find(e, etiqueta) != e.end();
    });
    porUrgencia(l);
    return l;
  }

  Lista visaoPrioridade(const std::vector<Tarefa>& todas, int prioridade) {
    Lista l = abertas(todas, [&](const Tarefa& t) { return lerMarcas(t.notas).prioridade == prioridade; });
    porUrgencia(l);
    return l;
  }

  Lista visaoSemData(const std::vector<Tarefa>& todas) {
    Lista l = abertas(todas, [](const Tarefa& t) { return t.vence.empty(); });
    porUrgencia(l);
    return l;
  }

  Lista visaoBusca(const std::vector<Tarefa>& todas, const std::vector<Tarefa>& antigas, std::string_view busca) {
    const std::string alvo = semAcento(busca);
    Lista out;
    if (alvo.empty()) return out;
    for (const auto* origem : {&todas, &antigas}) {
      for (const auto& t : *origem) {
        std::string palheiro = t.titulo + "\n" + textoDasNotas(t.notas) + "\n" + t.lista;
        for (const auto& e : lerMarcas(t.notas).etiquetas) palheiro += "\n@" + e;
        if (semAcento(palheiro).find(alvo) != std::string::npos) out.push_back(&t);
      }
    }
    std::ranges::stable_sort(out, {}, [](const Tarefa* t) { return t->feita; });
    return out;
  }

  std::vector<Dia> visaoConcluidas(const std::vector<Tarefa>& todas, const std::vector<Tarefa>& antigas) {
    std::map<std::string, Lista, std::greater<>> porDia;
    for (const auto* origem : {&todas, &antigas}) {
      for (const auto& t : *origem) {
        if (t.feita) porDia[diaLocalDe(t.concluidaEm)].push_back(&t);
      }
    }
    std::vector<Dia> out;
    for (auto& [iso, l] : porDia) {
      std::ranges::stable_sort(l, std::greater<>{}, [](const Tarefa* t) { return t->concluidaEm; });
      out.push_back({iso, std::move(l)});
    }
    return out;
  }

  std::vector<std::string> etiquetasDe(const std::vector<Tarefa>& todas) {
    std::set<std::string> nomes;
    for (const auto& t : todas) {
      if (t.feita) continue;
      for (auto& e : lerMarcas(t.notas).etiquetas) nomes.insert(e);
    }
    return {nomes.begin(), nomes.end()};
  }

  Lista subtarefasDe(const std::vector<Tarefa>& todas, std::string_view paiId) {
    Lista l;
    if (paiId.empty()) return l;
    for (const auto& t : todas) {
      if (t.pai == paiId) l.push_back(&t);
    }
    std::ranges::stable_sort(l, {}, [](const Tarefa* t) { return t->posicao; });
    return l;
  }

} // namespace norvald::tarefas
