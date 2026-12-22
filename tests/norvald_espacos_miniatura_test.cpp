// 20/12/2026 (F6): miniatura dos espaços (ícones por espaço), horas da ficha do clima e texto do "Tocando agora".
#include "shell/norvald/clima_ficha.h"
#include "shell/norvald/espacos_miniatura.h"
#include "shell/norvald/tocando_agora.h"
#include "tests/test_check.h"

namespace {
  WorkspaceWindowAssignment janela(const char* espaco, const char* app, const char* icone = "") {
    WorkspaceWindowAssignment j;
    j.workspaceKey = espaco;
    j.appId = app;
    j.iconName = icone;
    return j;
  }
  WeatherForecastHour hora(const char* iso) {
    WeatherForecastHour h;
    h.timeIso = iso;
    return h;
  }
} // namespace

int main() {
  // espaço 3 com 5 janelas: 4 apps distintos (Firefox repetido em caixa diferente), limite 3 -> +1
  const auto m = norvald::miniaturasPorEspaco(
      {janela("3", "firefox"), janela("3", "Firefox"), janela("3", "foot"), janela("3", "code"),
       janela("3", "zathura"), janela("16", ""), janela("1", "foot", "utilities-terminal")},
      3);
  TEST_CHECK(m.at("3").janelas == 5);
  TEST_CHECK(m.at("3").apps.size() == 3);
  TEST_CHECK(m.at("3").apps[0].appId == "firefox");
  TEST_CHECK(m.at("3").appsAlemDoLimite == 1);
  TEST_CHECK(m.at("16").janelas == 1 && m.at("16").apps.empty()); // sem appId conta, mas não vira ícone
  TEST_CHECK(m.at("1").apps[0].icone == "utilities-terminal");
  TEST_CHECK(m.find("2") == m.end());
  TEST_CHECK(norvald::textoJanelas(0) == "vazio");
  TEST_CHECK(norvald::textoJanelas(1) == "1 janela");
  TEST_CHECK(norvald::textoJanelas(4) == "4 janelas");

  // próximas horas: a partir da hora atual, inclusive, limitadas a n
  const std::vector<WeatherForecastHour> hs = {hora("2026-12-20T12:00"), hora("2026-12-20T13:00"),
                                               hora("2026-12-20T14:00"), hora("2026-12-20T15:00"),
                                               hora("2026-12-20T16:00")};
  const auto prox = norvald::proximasHoras(hs, "2026-12-20T14:37", 2);
  TEST_CHECK(prox.size() == 2 && prox[0].timeIso == "2026-12-20T14:00" && prox[1].timeIso == "2026-12-20T15:00");
  TEST_CHECK(norvald::proximasHoras(hs, "2026-12-21T00:10", 3).empty());
  TEST_CHECK(norvald::horaDoIso("2026-12-20T05:41") == "05:41");
  TEST_CHECK(norvald::horaDoIso("2026-12-20").empty());
  TEST_CHECK(norvald::diaDaSemanaCurto("2026-12-20") == "dom.");
  TEST_CHECK(norvald::diaDaSemanaCurto("2026-12-21") == "seg.");
  TEST_CHECK(norvald::diaDaSemanaCurto("x").empty());

  // Tocando agora
  const auto nada = norvald::textoTocando(std::nullopt);
  TEST_CHECK(!nada.ha && nada.titulo == "Nada tocando");
  MprisPlayerInfo p;
  p.identity = "Spotify";
  p.playbackStatus = "Playing";
  p.title = "Faixa";
  p.artists = {"A", "B"};
  const auto t = norvald::textoTocando(p);
  TEST_CHECK(t.ha && t.tocando && t.titulo == "Faixa" && t.detalhe == "A, B");
  p.title.clear();
  p.artists.clear();
  TEST_CHECK(norvald::textoTocando(p).titulo == "Spotify");
  auto a = norvald::assinaturaTocando(p);
  p.playbackStatus = "Paused";
  TEST_CHECK(a != norvald::assinaturaTocando(p));
  p.positionUs = 5000000;
  TEST_CHECK(norvald::assinaturaTocando(p) == norvald::assinaturaTocando(p));
  return 0;
}
