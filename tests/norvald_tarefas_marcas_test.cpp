// Norvald OS: prioridade, hora e etiqueta nas notas, sem estragar o que o Muninn gravou.
#include "shell/norvald/tarefas_marcas.h"
#include "tests/test_check.h"

#include <string>
#include <vector>

using norvald::tarefas::escreverNotas;
using norvald::tarefas::lerMarcas;
using norvald::tarefas::Marcas;
using norvald::tarefas::textoDasNotas;

int main() {
  const std::string antigas = "Levar os papéis\n\nprioridade:alta\n\nhora:10:00\n\ncliente:exemplo_1";
  {
    const auto m = lerMarcas(antigas);
    TEST_CHECK(m.prioridade == 2);
    TEST_CHECK(m.hora == "10:00");
    TEST_CHECK(m.etiquetas.empty());
    TEST_CHECK(textoDasNotas(antigas) == "Levar os papéis");
    // sem mudar nada, as linhas ficam
    TEST_CHECK(escreverNotas(antigas, "Novo texto", m)
               == "Novo texto\n\nprioridade:alta\nhora:10:00\ncliente:exemplo_1");
  }
  {
    // etiqueta nova entra antes das linhas do Muninn, que ele lê de trás para a frente
    Marcas m = lerMarcas(antigas);
    m.etiquetas = {"lab", "rua"};
    const std::string s = escreverNotas(antigas, "t", m);
    TEST_CHECK(s == "t\n\netiqueta:lab,rua\nprioridade:alta\nhora:10:00\ncliente:exemplo_1");
    TEST_CHECK(lerMarcas(s).etiquetas == (std::vector<std::string>{"lab", "rua"}));
  }
  {
    Marcas m = lerMarcas(antigas);
    m.prioridade = 4;
    m.hora.clear();
    TEST_CHECK(escreverNotas(antigas, "t", m) == "t\n\ncliente:exemplo_1");
  }
  // linha desconhecida é preservada; valor que a tela não mostra também
  TEST_CHECK(escreverNotas("x\n\nprioridade:baixa\ncoisa_nova:1", "x", lerMarcas("prioridade:baixa"))
             == "x\n\ncoisa_nova:1\nprioridade:baixa");
  {
    Marcas m;
    m.prioridade = 1;
    m.hora = "25:00"; // inválida não é gravada
    TEST_CHECK(escreverNotas("", "", m) == "prioridade:urgente");
    TEST_CHECK(lerMarcas("prioridade:urgente").prioridade == 1);
    TEST_CHECK(lerMarcas("prioridade:media").prioridade == 3);
    TEST_CHECK(lerMarcas("hora:9h").hora.empty());
  }
  return 0;
}
