// 22/12/2026: miniatura de PDF (nome no cache, tipo), pedido dele.
#include "shell/norvald/miniaturas.h"
#include "tests/test_check.h"

using namespace norvald;

int main() {
  // tipo pela extensão
  TEST_CHECK(Miniaturas::tipoDe("/a/b.PDF") == Miniaturas::Tipo::Pdf);
  TEST_CHECK(Miniaturas::tipoDe("/a/b.jpeg") == Miniaturas::Tipo::Imagem);
  TEST_CHECK(Miniaturas::tipoDe("/a/b.docx") == Miniaturas::Tipo::Nenhuma);
  TEST_CHECK(Miniaturas::tipoDe("/a/pdf") == Miniaturas::Tipo::Nenhuma);

  // nome no cache: estável e muda com caminho, tamanho, data ou lado
  const auto n = Miniaturas::nomeNoCache("/x.pdf", 10, 100, 512);
  TEST_CHECK(n == Miniaturas::nomeNoCache("/x.pdf", 10, 100, 512));
  TEST_CHECK(n != Miniaturas::nomeNoCache("/y.pdf", 10, 100, 512));
  TEST_CHECK(n != Miniaturas::nomeNoCache("/x.pdf", 11, 100, 512));
  TEST_CHECK(n != Miniaturas::nomeNoCache("/x.pdf", 10, 101, 512));
  TEST_CHECK(n != Miniaturas::nomeNoCache("/x.pdf", 10, 100, 1600));
  TEST_CHECK(n.ends_with("-512.png"));
  return 0;
}
