// 20/12/2026: data e hora, fusos, relógio de 24 h e idioma (frente F5), sem tocar no sistema.
#include "shell/norvald/data_hora.h"
#include "shell/norvald/idioma_sistema.h"

#include <cassert>

int main() {
  using namespace norvald;

  const auto e = DataHora::interpretarShow("Timezone=America/Sao_Paulo\nCanNTP=yes\nNTP=yes\nNTPSynchronized=no\n");
  assert(e.lido && e.fuso == "America/Sao_Paulo" && e.ntpDisponivel && e.ntpLigado && !e.sincronizado);
  // diagnóstico de 20/12: sem timesyncd o timedated diz CanNTP=no
  const auto sem = DataHora::interpretarShow("Timezone=UTC\nCanNTP=no\nNTP=no\nNTPSynchronized=no\n");
  assert(sem.lido && !sem.ntpDisponivel && !sem.ntpLigado);
  assert(!DataHora::interpretarShow("").lido);

  const auto fusos = DataHora::interpretarFusos("America/Sao_Paulo\nAmerica/Santiago\nEurope/Sao_Tome\n\nAsia/Tokyo\n");
  assert(fusos.size() == 4);
  assert(DataHora::filtrarFusos(fusos, "", 7).empty());
  assert(DataHora::filtrarFusos(fusos, "São Paulo", 7) == std::vector<std::string>{"America/Sao_Paulo"});
  assert(DataHora::filtrarFusos(fusos, "sao", 7).size() == 2);
  assert(DataHora::filtrarFusos(fusos, "sao", 1).size() == 1);
  assert(DataHora::filtrarFusos(fusos, "europe tome", 7).size() == 1);
  assert(DataHora::filtrarFusos(fusos, "zzz", 7).empty());
  assert(DataHora::nomeDoFuso("America/Sao_Paulo") == "Sao Paulo (America)");
  assert(DataHora::nomeDoFuso("UTC") == "UTC");

  assert(DataHora::e24h(DataHora::formatoRelogio(true)) && !DataHora::e24h(DataHora::formatoRelogio(false)));
  assert(DataHora::e24h("{:%H:%M}"));

  const auto f = DataHora::comandoFuso("Asia/Tokyo");
  assert(f[0] == "busctl" && f[1] == "--allow-interactive-authorization=true" && f[6] == "SetTimezone" && f[8] == "Asia/Tokyo");
  const auto n = DataHora::comandoNtp(false);
  assert(n[6] == "SetNTP" && n[8] == "false" && n[9] == "true");

  const auto st = IdiomaSistema::interpretarStatus(
      "System Locale: LANG=pt_BR.UTF-8\n               LC_TIME=en_GB.UTF-8\n    VC Keymap: (unset)\n   X11 Layout: x\n");
  assert(st.idioma == "pt_BR" && st.regional == "en_GB");
  const auto simples = IdiomaSistema::interpretarStatus("System Locale: LANG=pt_BR.UTF-8\n    VC Keymap: (unset)\n");
  assert(simples.idioma == "pt_BR" && simples.regional == "pt_BR");
  assert(IdiomaSistema::interpretarStatus("System Locale: n/a\n").idioma.empty());

  assert(IdiomaSistema::montarLista({"pt_BR", "pt_BR"}).size() == 1);
  const auto l = IdiomaSistema::montarLista({"en_US", "pt_BR"});
  assert(l.size() == 6 && l[0] == "LANG=en_US.UTF-8" && l[1] == "LC_TIME=pt_BR.UTF-8");
  const auto c = IdiomaSistema::comando({"en_US", "en_US"});
  assert(c[6] == "SetLocale" && c[7] == "asb" && c[8] == "1" && c[9] == "LANG=en_US.UTF-8" && c[10] == "true");

  const auto d = IdiomaSistema::disponiveis("C\npt_BR\npt_BR.utf8\nen_US.utf8\nja_JP.utf8\n");
  assert(d.size() == 2 && d[0].codigo == "pt_BR" && d[1].codigo == "en_US");
  return 0;
}
