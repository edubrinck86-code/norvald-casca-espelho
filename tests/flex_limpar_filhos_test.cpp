// Norvald (14/12/2026): o painel do meio derrubava a casca ao abrir. A faixa dos espaços tinha fundo (setFill) e
// era refeita tirando todos os filhos, inclusive o nó do fundo; o Flex seguia apontando para ele e o layout usava
// memória liberada. clearChildren() tira o conteúdo e poupa o fundo.
#include "tests/test_check.h"
#include "ui/controls/flex.h"
#include "ui/controls/label.h"
#include "ui/palette.h"

#include <memory>

int main() {
  Flex faixa;
  faixa.setFill(rgba(0.1F, 0.2F, 0.1F, 0.9F));
  faixa.setRadius(18.0F);
  const std::size_t soFundo = faixa.children().size();
  TEST_CHECK(soFundo == 1);

  for (int i = 0; i < 3; ++i) {
    faixa.addChild(std::make_unique<Label>());
  }
  TEST_CHECK(faixa.children().size() == soFundo + 3);

  faixa.clearChildren();
  TEST_CHECK(faixa.children().size() == soFundo);
  TEST_CHECK(!faixa.children().front()->participatesInLayout()); // o que sobrou é o fundo

  // redimensionar mexe no fundo; com o fundo apagado, isto era uso de memória liberada
  faixa.setSize(200.0F, 66.0F);
  faixa.setFill(rgba(0.2F, 0.2F, 0.2F, 1.0F));
  faixa.addChild(std::make_unique<Label>());
  TEST_CHECK(faixa.children().size() == soFundo + 1);

  // sem fundo, limpa tudo
  Flex simples;
  simples.addChild(std::make_unique<Label>());
  simples.clearChildren();
  TEST_CHECK(simples.children().empty());
  return 0;
}
