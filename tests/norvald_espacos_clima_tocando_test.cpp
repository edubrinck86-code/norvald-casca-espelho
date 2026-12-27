// 20/12/2026 (F6): linha dos espaços, horas da ficha do clima e texto do "Tocando agora".
#include "shell/norvald/clima_ficha.h"
#include "shell/norvald/espacos_faixa.h"
#include "shell/norvald/tocando_agora.h"
#include "tests/test_check.h"

namespace {
  WeatherForecastHour hora(const char* iso) {
    WeatherForecastHour h;
    h.timeIso = iso;
    return h;
  }
} // namespace

int main() {
  // a linha dos espaços: número em romano; o "+" ocupa um lugar; passou de sete, segunda linha; daí em diante rola
  using norvald::faixa::altura;
  using norvald::faixa::romano;
  TEST_CHECK(romano(1) == "I" && romano(4) == "IV" && romano(9) == "IX" && romano(16) == "XVI");
  TEST_CHECK(romano(0).empty() && romano(40).empty());
  TEST_CHECK(altura(1) == altura(6) && altura(7) > altura(6) && altura(16) == altura(7));

  // próximas horas: a partir da hora atual, inclusive, limitadas a n
  const std::vector<WeatherForecastHour> hs = {hora("2026-12-20T12:00"), hora("2026-12-20T13:00"),
                                               hora("2026-12-20T14:00"), hora("2026-12-20T15:00"),
                                               hora("2026-12-20T16:00")};
  const auto prox = norvald::proximasHoras(hs, "2026-12-20T14:37", 2);
  TEST_CHECK(prox.size() == 2 && prox[0].timeIso == "2026-12-20T14:00" && prox[1].timeIso == "2026-12-20T15:00");
  TEST_CHECK(norvald::proximasHoras(hs, "2026-12-21T00:10", 3).empty());
  // o título diz quando chove; já chovendo, ou sem chuva à vista, só o tempo de agora
  {
    auto h2 = hs;
    TEST_CHECK(norvald::tituloDoClima(h2, 3).find("chuva") == std::string::npos);
    h2[3].weatherCode = 61;
    TEST_CHECK(norvald::tituloDoClima(h2, 3).ends_with(", chuva às 15 h"));
    TEST_CHECK(norvald::tituloDoClima(h2, 61).find(" às ") == std::string::npos);
  }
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
  // a barra do Tocando: percorrido, total e fração; a duração que chega depois refaz o cartão, a posição não
  constexpr std::int64_t seg = 1000000;
  const auto tempo = norvald::tempoDaFaixa(65 * seg, 260 * seg);
  TEST_CHECK(tempo.ha && tempo.passado == "1:05" && tempo.total == "4:20" && tempo.fracao == 0.25F);
  TEST_CHECK(norvald::tempoDaFaixa(300 * seg, 260 * seg).fracao == 1.0F);
  TEST_CHECK(norvald::tempoDaFaixa(-seg, 260 * seg).passado == "0:00");
  TEST_CHECK(!norvald::tempoDaFaixa(5 * seg, 0).ha && !norvald::tempoDaFaixa(5 * seg, INT64_MAX).ha);
  a = norvald::assinaturaTocando(p);
  p.positionUs = 9 * seg;
  TEST_CHECK(a == norvald::assinaturaTocando(p));
  p.lengthUs = 260 * seg;
  TEST_CHECK(a != norvald::assinaturaTocando(p));
  return 0;
}
