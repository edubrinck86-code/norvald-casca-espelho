// Norvald OS (14/12/2026): editar as notas de uma tarefa no painel do meio não pode perder os metadados do Muninn.
#include "shell/norvald/muninn_notas.h"
#include "tests/test_check.h"

#include <string>
#include <vector>

using norvald::muninn::ehMetadado;
using norvald::muninn::juntar;
using norvald::muninn::separar;

int main() {
  // o que o Muninn grava hoje
  TEST_CHECK(ehMetadado("prioridade:alta"));
  TEST_CHECK(ehMetadado("hora:10:00"));
  TEST_CHECK(ehMetadado("cliente:client_abc123"));
  TEST_CHECK(ehMetadado("nota:note_9"));
  // texto de gente não é metadado
  TEST_CHECK(!ehMetadado("Ligar para: Ana"));
  TEST_CHECK(!ehMetadado("Obs:texto"));
  TEST_CHECK(!ehMetadado("prioridade: alta"));
  TEST_CHECK(!ehMetadado("prioridade:"));
  TEST_CHECK(!ehMetadado(":x"));
  TEST_CHECK(!ehMetadado(""));

  {
    const auto s = separar("Levar os PPPs\nconferir a p. 2\n\nprioridade:alta\nhora:10:00");
    TEST_CHECK(s.texto == "Levar os PPPs\nconferir a p. 2");
    TEST_CHECK(s.meta == (std::vector<std::string>{"prioridade:alta", "hora:10:00"}));
  }
  {
    // só metadados: texto vazio, metadados intactos
    const auto s = separar("cliente:client_1\nnota:note_2");
    TEST_CHECK(s.texto.empty());
    TEST_CHECK(s.meta.size() == 2);
    TEST_CHECK(juntar("", s.meta) == "cliente:client_1\nnota:note_2");
  }
  {
    // ida e volta: editar o texto devolve os metadados no fim, na mesma ordem
    const auto s = separar("prioridade:baixa\nantigo\r\nhora:08:30\r\n");
    TEST_CHECK(s.texto == "antigo");
    TEST_CHECK(s.meta == (std::vector<std::string>{"prioridade:baixa", "hora:08:30"}));
    TEST_CHECK(juntar("  novo texto \n", s.meta) == "novo texto\n\nprioridade:baixa\nhora:08:30");
  }
  TEST_CHECK(separar("").texto.empty());
  TEST_CHECK(juntar("só texto", {}) == "só texto");
  return 0;
}
