// 20/12/2026 (G7): a lista de apps escondidos por padrão não pode pegar os que ficam.
#include "system/apps_ocultos.h"
#include "tests/test_check.h"

int main() {
  for (auto id : {"org.gnome.Nautilus", "org.gnome.Console", "debian-xterm", "debian-uxterm", "info",
                  "org.gnome.SystemMonitor", "org.gnome.Music", "vim", "Albion Online",
                  "TBH Task Bar Hero"}) {
    TEST_CHECK(appOculto(id));
  }
  // decisão 2 do Opus: ficam (Discos voltou em 21/12: única tela de formatar pendrive/HD)
  for (auto id : {"org.gnome.Calculator", "org.gnome.Software", "org.gnome.DiskUtility", "org.gnome.baobab", "org.freedesktop.IBus.Setup",
                  "org.gnome.Evince", "org.gnome.Loupe", "dev.noctalia.Noctalia.Annotator",
                  "onlyoffice-desktopeditors", "norvald-arquivos", "foot", "norvald"}) {
    TEST_CHECK(!appOculto(id));
  }
  TEST_CHECK(!appOculto(""));
  return 0;
}
