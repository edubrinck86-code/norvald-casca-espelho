// 20/12/2026: tela Contas conectadas: rótulo, subtítulo, trava do caminho D-Bus e aviso da reconexão.
#include "shell/norvald/contas_logica.h"
#include "tests/test_check.h"

using namespace norvald;

int main() {
  ContaOnline g{.caminho = "/org/gnome/OnlineAccounts/Accounts/account_1", .provedor = "Google",
                .identidade = "a@gmail.com", .precisaLogin = false, .usos = {"Agenda", "Tarefas"}};
  TEST_CHECK(ContasLogica::rotulo(g) == "Google · a@gmail.com");
  TEST_CHECK(ContasLogica::subtitulo(g) == "Usada em: Agenda, Tarefas");

  g.usos.clear();
  TEST_CHECK(ContasLogica::subtitulo(g) == "Conectada");
  g.precisaLogin = true;
  TEST_CHECK(ContasLogica::subtitulo(g) == "Precisa entrar de novo"); // atenção vence os usos
  g.identidade.clear();
  TEST_CHECK(ContasLogica::rotulo(g) == "Google");

  TEST_CHECK(ContasLogica::caminhoValido("/org/gnome/OnlineAccounts/Accounts/account_1688_0"));
  TEST_CHECK(!ContasLogica::caminhoValido(""));
  TEST_CHECK(!ContasLogica::caminhoValido("/org/gnome/OnlineAccounts/Accounts/"));
  TEST_CHECK(!ContasLogica::caminhoValido("/org/freedesktop/Notifications"));
  TEST_CHECK(!ContasLogica::caminhoValido("/org/gnome/OnlineAccounts/Accounts/a/../b"));
  TEST_CHECK(!ContasLogica::caminhoValido("/org/gnome/OnlineAccounts/Accounts/a b"));

  TEST_CHECK(ContasLogica::avisoReconexao(true) == "Conta reconectada.");
  TEST_CHECK(ContasLogica::avisoReconexao(false).find("navegador") != std::string::npos);

  // sem a variável antes do programa, a janela sai calada no Wayfire
  const std::vector<std::string> janela{"env", "XDG_CURRENT_DESKTOP=GNOME", "gnome-control-center", "online-accounts"};
  TEST_CHECK(ContasLogica::comandoJanela() == janela);

  std::vector<ContaOnline> v{{.precisaLogin = true}, {}, {.precisaLogin = true}};
  TEST_CHECK(ContasLogica::contasComAtencao(v) == 2);
  TEST_CHECK(ContasLogica::contasComAtencao({}) == 0);
  return 0;
}
