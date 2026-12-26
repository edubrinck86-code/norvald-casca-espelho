// 24/12/2026: nome do grupo de cada app aberto pela casca.
#include "system/app_scope.h"
#include "tests/test_check.h"

int main() {
  TEST_CHECK(app_scope::nomeDoGrupo("org.gnome.Evince", 42) == "app-org.gnome.Evince-42.scope");
  TEST_CHECK(app_scope::nomeDoGrupo("meu app/ação", 7) == "app-meu_app_a____o-7.scope");
  TEST_CHECK(app_scope::nomeDoGrupo("", 7) == "app-app-7.scope");
  TEST_CHECK(app_scope::nomeDoGrupo(std::string(300, 'a'), 7).size() < 120);
  return 0;
}
