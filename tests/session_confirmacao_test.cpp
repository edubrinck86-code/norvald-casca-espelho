// 20/12/2026 (F2): quais ações pedem a janela de confirmação e o duplo clique da tela de bloqueio.
#include "shell/session/session_confirmacao.h"
#include "shell/session/session_duplo_clique.h"
#include "tests/test_check.h"

int main() {
  using namespace norvald;
  for (const char* a : {"shutdown", "reboot", "reboot_uefi", "logout"}) {
    TEST_CHECK(sessaoPedeConfirmacao(a));
    const auto t = textoConfirmacao(a);
    TEST_CHECK(t.has_value());
    TEST_CHECK(!t->titulo.empty() && !t->rotuloConfirmar.empty() && !t->glyph.empty());
  }
  for (const char* a : {"lock", "suspend", "lock_and_suspend", "command", ""}) {
    TEST_CHECK(!sessaoPedeConfirmacao(a));
    TEST_CHECK(!textoConfirmacao(a).has_value());
  }

  SessionDuploClique d;
  TEST_CHECK(!d.confirma("shutdown", 1000));
  TEST_CHECK(d.confirma("shutdown", 2000));
  TEST_CHECK(!d.confirma("shutdown", 2500)); // desarmou: precisa de novo
  TEST_CHECK(!d.confirma("reboot", 3000));   // outra ação rearma
  TEST_CHECK(!d.confirma("shutdown", 3500));
  TEST_CHECK(!d.confirma("shutdown", 3500 + SessionDuploClique::kJanelaMs + 1)); // janela vencida
  TEST_CHECK(d.confirma("shutdown", 3500 + SessionDuploClique::kJanelaMs + 2));
  return 0;
}
