// Norvald OS: o que cada visão das Tarefas mostra e em que ordem.
#include "shell/norvald/tarefas_memoria.h"
#include "shell/norvald/tarefas_visoes.h"
#include "tests/test_check.h"

#include <string>
#include <vector>

namespace tf = norvald::tarefas;
using norvald::Tarefa;

namespace {

  Tarefa nova(std::string id, std::string vence, std::string notas, std::string posicao, std::string lista = "a") {
    Tarefa t;
    t.id = id;
    t.titulo = "tarefa " + id;
    t.vence = std::move(vence);
    t.notas = std::move(notas);
    t.posicao = std::move(posicao);
    t.listaId = std::move(lista);
    return t;
  }

  std::string ids(const tf::Lista& l) {
    std::string s;
    for (const auto* t : l) s += t->id + " ";
    return s;
  }

} // namespace

int main() {
  const std::string hoje = "2026-12-02";
  std::vector<Tarefa> todas{
      nova("velha", "2026-11-30", "", "1"),
      nova("ontem", "2026-12-01", "prioridade:urgente", "2"),
      nova("tarde", hoje, "prioridade:alta\nhora:18:00", "3"),
      nova("cedo", hoje, "prioridade:alta\nhora:08:00", "4"),
      nova("urgente", hoje, "prioridade:urgente\netiqueta:lab", "5"),
      nova("amanha", "2026-12-03", "Ação no banco", "6"),
      nova("solta", "", "", "0", "b"),
  };
  todas.push_back(nova("feita", hoje, "", "7"));
  todas.back().feita = true;
  todas.back().concluidaEm = "2026-12-02T15:00:00Z";
  std::vector<Tarefa> antigas{nova("antiga", "", "", "1")};
  antigas[0].feita = true;
  antigas[0].concluidaEm = "2026-11-28T15:00:00Z";

  const auto h = tf::visaoHoje(todas, hoje);
  TEST_CHECK(ids(h.atrasadas) == "velha ontem ");
  TEST_CHECK(ids(h.doDia) == "urgente cedo tarde ");

  const auto p = tf::visaoProximos(todas, hoje, 3);
  TEST_CHECK(p.size() == 3);
  TEST_CHECK(p[1].iso == "2026-12-03");
  TEST_CHECK(ids(p[1].tarefas) == "amanha ");
  TEST_CHECK(p[2].tarefas.empty());

  TEST_CHECK(ids(tf::visaoLista(todas, "a")) == "velha ontem tarde cedo urgente amanha ");
  TEST_CHECK(ids(tf::visaoSemData(todas)) == "solta ");
  TEST_CHECK(ids(tf::visaoEtiqueta(todas, "lab")) == "urgente ");
  TEST_CHECK(tf::etiquetasDe(todas) == std::vector<std::string>{"lab"});
  TEST_CHECK(ids(tf::visaoBusca(todas, antigas, "acao")) == "amanha ");
  TEST_CHECK(ids(tf::visaoBusca(todas, antigas, "antiga")) == "antiga ");
  TEST_CHECK(tf::visaoBusca(todas, antigas, "").empty());

  const auto c = tf::visaoConcluidas(todas, antigas);
  TEST_CHECK(c.size() == 2);
  TEST_CHECK(ids(c[0].tarefas) == "feita ");
  TEST_CHECK(ids(c[1].tarefas) == "antiga ");

  // subtarefa logo abaixo da mãe; apagar a mãe leva as filhas e desfazer devolve
  todas.push_back(nova("filha", "", "", "1"));
  todas.back().pai = "ontem";
  TEST_CHECK(ids(tf::visaoLista(todas, "a")) == "velha ontem filha tarde cedo urgente amanha ");
  TEST_CHECK(ids(tf::subtarefasDe(todas, "ontem")) == "filha ");
  auto fora = tf::retirar(todas, "ontem");
  TEST_CHECK(fora.size() == 2);
  TEST_CHECK(tf::achar(todas, "filha") == nullptr);
  tf::devolver(todas, std::move(fora));
  TEST_CHECK(tf::achar(todas, "filha") != nullptr);

  // reordenar devolve quem passa a vir antes
  const auto antes = tf::reordenar(todas, "tarde", -1);
  TEST_CHECK(antes.has_value() && *antes == "velha");
  TEST_CHECK(ids(tf::visaoLista(todas, "a")) == "velha tarde ontem filha cedo urgente amanha ");
  const auto primeira = tf::reordenar(todas, "tarde", -1);
  TEST_CHECK(primeira.has_value() && primeira->empty());
  TEST_CHECK(!tf::reordenar(todas, "tarde", -1).has_value());

  // a nova vai para o topo da lista
  tf::inserirNoTopo(todas, nova("topo", "", "", ""));
  TEST_CHECK(tf::visaoLista(todas, "a").front()->id == "topo");
  tf::inserirNoTopo(todas, nova("topo2", "", "", ""));
  TEST_CHECK(tf::visaoLista(todas, "a").front()->id == "topo2");

  // mudar de lista leva as filhas e mantém o id
  tf::trocarDeLista(todas, "ontem", {"b", "Casa"});
  TEST_CHECK(tf::achar(todas, "ontem")->listaId == "b");
  TEST_CHECK(tf::achar(todas, "filha")->listaId == "b");
  return 0;
}
