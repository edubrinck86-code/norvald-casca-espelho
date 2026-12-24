// 22/12/2026: "X" e "X-Claro" são o mesmo tema de ícones nos dois modos, e a casca troca na hora.
#include "system/icon_resolver.h"
#include "tests/test_check.h"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

namespace {
  fs::path raiz;

  std::string criarTema(const std::string& nome) {
    const fs::path pasta = raiz / "icons" / nome;
    fs::create_directories(pasta / "scalable/apps");
    std::ofstream(pasta / "index.theme") << "[Icon Theme]\nName=" << nome
                                         << "\nDirectories=scalable/apps\n[scalable/apps]\nSize=128\nMinSize=16\n"
                                            "MaxSize=512\nType=Scalable\n";
    const fs::path icone = pasta / "scalable/apps/app-teste.svg";
    std::ofstream(icone) << "<svg/>";
    return icone.string();
  }

  void escolher(const std::string& nome) {
    std::ofstream(raiz / ".config/gtk-3.0/settings.ini") << "[Settings]\ngtk-icon-theme-name=" << nome << "\n";
  }
} // namespace

int main() {
  char modelo[] = "/tmp/noctalia-icones-claro-XXXXXX";
  if (mkdtemp(modelo) == nullptr) {
    std::perror("mkdtemp");
    return 1;
  }
  raiz = modelo;
  std::atexit([] {
    std::error_code ec;
    fs::remove_all(raiz, ec);
  });
  setenv("HOME", raiz.c_str(), 1);
  setenv("XDG_DATA_HOME", raiz.c_str(), 1);
  setenv("XDG_DATA_DIRS", raiz.c_str(), 1);
  setenv("GSETTINGS_BACKEND", "memory", 1);
  fs::create_directories(raiz / ".config/gtk-3.0");
  const std::string escuro = criarTema("TemaTeste");
  const std::string claro = criarTema("TemaTeste-Claro");
  const std::string semPar = criarTema("SemPar");
  escolher("TemaTeste");

  IconResolver resolver;
  TEST_CHECK(IconResolver::setLightMode(false).empty());
  TEST_CHECK(resolver.resolve("app-teste", 48) == escuro);

  // escuro -> claro: outro jogo de ícones, e o nome para gravar no gsettings
  TEST_CHECK(IconResolver::setLightMode(true) == "TemaTeste-Claro");
  TEST_CHECK(IconResolver::checkThemePlanChanged());
  TEST_CHECK(resolver.resolve("app-teste", 48) == claro);

  // o gsettings já ficou no claro e a casca volta ao escuro
  escolher("TemaTeste-Claro");
  TEST_CHECK(IconResolver::setLightMode(true).empty());
  TEST_CHECK(IconResolver::setLightMode(false) == "TemaTeste");
  TEST_CHECK(IconResolver::checkThemePlanChanged());
  TEST_CHECK(resolver.resolve("app-teste", 48) == escuro);

  // tema sem par: nada muda no claro
  escolher("SemPar");
  TEST_CHECK(IconResolver::setLightMode(true).empty());
  IconResolver::checkThemePlanChanged();
  TEST_CHECK(resolver.resolve("app-teste", 48) == semPar);
  return 0;
}
