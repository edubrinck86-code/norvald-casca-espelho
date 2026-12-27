// Norvald OS: a adição rápida em pt-BR não pode trocar o dia, nem comer palavra do título.
#include "shell/norvald/tarefas_datas.h"
#include "shell/norvald/tarefas_frase.h"
#include "tests/test_check.h"

#include <string>
#include <vector>

using norvald::tarefas::lerFrase;
namespace tf = norvald::tarefas;

int main() {
  const std::string hoje = "2026-12-02"; // quarta
  const std::vector<norvald::ListaDeTarefas> listas{{"a", "Minhas tarefas"}, {"b", "Casa"}, {"c", "Saúde"}};

  {
    const auto f = lerFrase("pagar luz amanhã 9h p1 #Casa @rua", hoje, listas);
    TEST_CHECK(f.titulo == "pagar luz");
    TEST_CHECK(f.data == "2026-12-03");
    TEST_CHECK(f.dataDita == "amanhã");
    TEST_CHECK(f.hora == "09:00");
    TEST_CHECK(f.prioridade == 1);
    TEST_CHECK(f.listaId == "b");
    TEST_CHECK(f.etiquetas == std::vector<std::string>{"rua"});
  }
  TEST_CHECK(lerFrase("x hoje", hoje, listas).data == hoje);
  TEST_CHECK(lerFrase("x depois de amanhã", hoje, listas).data == "2026-12-04");
  TEST_CHECK(lerFrase("x sexta-feira", hoje, listas).data == "2026-12-04");
  TEST_CHECK(lerFrase("x SÁBADO", hoje, listas).data == "2026-12-05");
  TEST_CHECK(lerFrase("x quarta", hoje, listas).data == hoje);
  TEST_CHECK(lerFrase("x seg", hoje, listas).data == "2026-12-07");
  TEST_CHECK(lerFrase("x 15/12", hoje, listas).data == "2026-12-15");
  TEST_CHECK(lerFrase("x 1/12", hoje, listas).data == "2027-12-01"); // já passou: ano que vem
  TEST_CHECK(lerFrase("x 5/1/2028", hoje, listas).data == "2028-01-05");
  TEST_CHECK(lerFrase("x 31/02", hoje, listas).data.empty());
  TEST_CHECK(lerFrase("x 31/02", hoje, listas).titulo == "x 31/02");
  {
    const auto f = lerFrase("reunião às 14:30", hoje, listas);
    TEST_CHECK(f.titulo == "reunião");
    TEST_CHECK(f.hora == "14:30");
    TEST_CHECK(f.data == hoje); // hora sem dia é hoje
  }
  // palavras comuns que não são dia nem hora
  TEST_CHECK(lerFrase("ter paciência com o dom dele", hoje, listas).data.empty());
  TEST_CHECK(lerFrase("pedir segunda via do boleto", hoje, listas).data.empty());
  TEST_CHECK(lerFrase("ver 25h e 9:", hoje, listas).hora.empty());
  TEST_CHECK(lerFrase("p5 nota", hoje, listas).prioridade == 0);
  // lista com espaço e acento; lista que não existe fica no título
  TEST_CHECK(lerFrase("a #minhas tarefas", hoje, listas).listaId == "a");
  TEST_CHECK(lerFrase("a #minhas tarefas", hoje, listas).titulo == "a");
  TEST_CHECK(lerFrase("a #saude", hoje, listas).listaId == "c");
  TEST_CHECK(lerFrase("a #nada", hoje, listas).titulo == "a #nada");
  TEST_CHECK(tf::semAcento("AÇÃO Ímpar") == "acao impar");

  TEST_CHECK(tf::somarDias("2026-12-31", 1) == "2027-01-01");
  TEST_CHECK(tf::diasEntre("2026-12-02", "2026-12-01") == -1);
  TEST_CHECK(tf::rotuloData("2026-12-02", hoje) == "Hoje");
  TEST_CHECK(tf::rotuloData("2026-12-03", hoje) == "Amanhã");
  TEST_CHECK(tf::rotuloData("2026-12-04", hoje) == "sexta");
  TEST_CHECK(tf::rotuloData("2026-12-20", hoje) == "20 dez.");
  TEST_CHECK(tf::rotuloData("2027-03-01", hoje) == "1 mar. 2027");
  return 0;
}
