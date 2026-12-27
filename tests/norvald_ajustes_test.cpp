// Norvald: o que a janela de Configurações mostra depois do mapa (norvald-distro/docs/os/v4/CRUZAMENTO-27-12.md).

#include "config/config_types.h"
#include "i18n/i18n_service.h"
#include "shell/norvald/ajustes_mapa.h"
#include "shell/settings/settings_registry.h"
#include "tests/test_check.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <print>
#include <set>
#include <string>

int main(int argc, char* argv[]) {
  using S = settings::SettingsSection;
  if (argc != 2) {
    std::println(stderr, "norvald_ajustes_test: falta a pasta assets");
    return 1;
  }
  setenv("NOCTALIA_APP_ASSETS_DIR", argv[1], 1);
  i18n::Service::instance().init("pt-BR");

  const Config config{};
  auto opcoes = settings::buildSettingsRegistry(config, nullptr);
  const auto antes = opcoes.size();
  norvald::reorganizarAjustes(opcoes);
  TEST_CHECK(!opcoes.empty() && opcoes.size() < antes);

  // tudo que ficou mora numa seção que aparece na lateral (a Barra tem lista própria)
  for (const auto& o : opcoes) {
    const auto descritores = settings::settingsSectionDescriptors();
    const auto d = std::ranges::find(descritores, o.section, &settings::SettingsSectionDescriptor::section);
    TEST_CHECK(d != descritores.end());
    if (!d->sidebar && o.section != S::Bar) {
      std::println(stderr, "fora da lateral: {} ({})", o.title, d->id);
      TEST_CHECK(false);
    }
    const auto grupo = i18n::tr("settings.navigation.groups." + o.group);
    if (grupo.starts_with("settings.navigation")) {
      std::println(stderr, "grupo sem nome: {}", o.group);
      TEST_CHECK(false);
    }
  }

  // nada de script nem plugin (ele, 27/12/2026)
  for (const auto& o : opcoes) {
    TEST_CHECK(o.path.empty() || (o.path.front() != "hooks" && o.path.front() != "plugins"));
  }

  // cada grupo vira um cartão só: não pode sair, entrar outro e voltar
  std::set<std::string> fechados;
  std::string atual;
  for (const auto& o : opcoes) {
    const auto chave = std::to_string(static_cast<int>(o.section)) + ":" + o.group;
    if (chave != atual) {
      TEST_CHECK(fechados.insert(chave).second);
      atual = chave;
    }
  }

  const auto simples = std::ranges::count_if(opcoes, [](const auto& o) { return !o.advanced; });
  std::println("{} ajustes, {} sem o Avançado (eram {})", opcoes.size(), simples, antes);
  TEST_CHECK(norvald::secaoAtual("calendar") == "notifications");
  TEST_CHECK(norvald::secaoAtual("power") == "power");
  return 0;
}
