// O que a ilha entende das respostas dos nossos apps: dia inteiro, dia seguinte, hora daqui, semana até domingo e erro.
#include "shell/norvald/ilha_apps.h"
#include "tests/test_check.h"

#include <chrono>
#include <format>

#include <cstdlib>
#include <ctime>
#include <string>

using namespace norvald::ilha;

namespace {
  std::string dito(std::chrono::system_clock::time_point t) {
    const std::time_t tt = std::chrono::system_clock::to_time_t(t);
    std::tm l{};
    localtime_r(&tt, &l);
    char b[32];
    (void)std::strftime(b, sizeof b, "%Y-%m-%d %H:%M", &l);
    return b;
  }

  void agenda() {
    const auto evs = lerAgenda(R"({"certo":true,"em_dia":true,"falha":"","compromissos":[
      {"id":"a","titulo":"Aula","dia":"2026-12-30","ate_dia":"2026-12-30","dia_inteiro":false,"inicio":"14:00","fim":"15:00","agenda":"Minha","local":"Sala 3"},
      {"id":"b","titulo":"Viagem","dia":"2026-12-31","ate_dia":"2027-01-02","dia_inteiro":true,"agenda":"Minha"},
      {"id":"c","titulo":"Festa","dia":"2026-12-31","ate_dia":"2027-01-01","dia_inteiro":false,"inicio":"22:00","fim":"02:00"},
      {"id":"d","titulo":"Quebrado","dia":"2026-02-31","dia_inteiro":true},
      {"id":"e","titulo":"Sem fim","dia":"2026-12-30","inicio":"08:00"},
      {"id":"f","titulo":"Hora ruim","dia":"2026-12-30","inicio":"8h"}]})");
    TEST_CHECK(evs.has_value());
    TEST_CHECK(evs->size() == 4);
    TEST_CHECK(dito((*evs)[0].start) == "2026-12-30 14:00");
    TEST_CHECK(dito((*evs)[0].end) == "2026-12-30 15:00");
    TEST_CHECK((*evs)[0].location == "Sala 3");
    TEST_CHECK((*evs)[1].allDay);
    TEST_CHECK(dito((*evs)[1].end) == "2027-01-03 00:00"); // o último dia conta inteiro
    TEST_CHECK(dito((*evs)[2].end) == "2027-01-01 02:00");
    TEST_CHECK((*evs)[3].start == (*evs)[3].end);

    TEST_CHECK(lerAgenda(R"({"certo":true,"compromissos":[]})")->empty());
    TEST_CHECK(!lerAgenda(R"({"certo":false,"erro":"A Agenda está sem conta."})").has_value());
    TEST_CHECK(!lerAgenda("").has_value());
  }

  void tarefas() {
    const auto t = lerTarefas(R"({"certo":true,"falha":0,"listas":[],"tarefas":[
      {"id":"1","titulo":"Atrasada","dia":"2026-12-18","feita":false,"lista":"Casa"},
      {"id":"2","titulo":"De hoje","dia":"2026-12-29","feita":false,"lista":"Casa"},
      {"id":"3","titulo":"Domingo","dia":"2027-01-03","feita":false,"lista":"Casa"},
      {"id":"4","titulo":"Segunda","dia":"2027-01-04","feita":false,"lista":"Casa"},
      {"id":"5","titulo":"Solta","dia":"","feita":false,"lista":"Casa"},
      {"id":"6","titulo":"Pronta","dia":"2026-12-18","feita":true,"lista":"Casa"},
      {"titulo":"sem id"}]})");
    constexpr auto kHoje = "2026-12-29"; // terça
    TEST_CHECK(t.certo);
    TEST_CHECK(t.todas.size() == 6);
    TEST_CHECK(quando(t.todas[0], kHoje) == Quando::Atrasada);
    TEST_CHECK(quando(t.todas[1], kHoje) == Quando::Hoje);
    TEST_CHECK(quando(t.todas[2], kHoje) == Quando::Semana);
    TEST_CHECK(quando(t.todas[3], kHoje) == Quando::Depois);
    TEST_CHECK(quando(t.todas[4], kHoje) == Quando::SemData);
    TEST_CHECK(quando(t.todas[5], kHoje) == Quando::Feita);
    auto marcada = t.todas; // a marcada agora fica no grupo dela, e não conta como aberta
    marcada[1].feita = marcada[1].agora = true;
    TEST_CHECK(quando(marcada[1], kHoje) == Quando::Hoje);
    TEST_CHECK(resumoDasTarefas(marcada, kHoje) != resumoDasTarefas(t.todas, kHoje));
    TEST_CHECK(quando(t.todas[2], "2027-01-03") == Quando::Hoje); // no domingo a semana acaba no próprio dia
    TEST_CHECK(quando(t.todas[3], "2027-01-03") == Quando::Depois);
    TEST_CHECK(resumoDasTarefas(t.todas, kHoje) == "2 para esta semana, 1 atrasada, 5 abertas ao todo");
    TEST_CHECK(resumoDasTarefas({t.todas[5]}, kHoje) == "Tudo feito");
    TEST_CHECK(resumoDasTarefas({t.todas[4]}, kHoje) == "Nada para esta semana, 1 aberta ao todo");

    TEST_CHECK(diaDito("2026-12-28", kHoje) == "ontem");
    TEST_CHECK(diaDito("2026-12-30", kHoje) == "amanhã");
    TEST_CHECK(diaDito("2027-01-01", kHoje) == "sexta");
    TEST_CHECK(diaDito("2027-01-15", kHoje) == "15/01/2027");
    TEST_CHECK(diaDito("2026-12-18", kHoje) == "18/12");
    TEST_CHECK(diaDito("", kHoje).empty());

    const auto ruim = lerTarefas(R"({"certo":false,"erro":"As Tarefas ainda não foram lidas do Google."})");
    TEST_CHECK(!ruim.certo && ruim.erro == "As Tarefas ainda não foram lidas do Google.");
    TEST_CHECK(!lerTarefas("lixo").erro.empty());
    TEST_CHECK(lerResposta(R"({"certo":true})").empty());
    TEST_CHECK(!lerResposta("").empty());
    // 02/01/2027: com 365 dias o app recusava e a agenda ficava vazia
    const auto agora = std::chrono::system_clock::now();
    const auto limite = std::format("{:%Y-%m-%d}", std::chrono::floor<std::chrono::days>(agora + std::chrono::days{363}));
    const auto pedido = pedidoDaAgenda(agora);
    TEST_CHECK(pedido.substr(pedido.find("\"ate\":\"") + 7, 10) <= limite);
    TEST_CHECK(pedidoDeConcluir("a\"b", true) == R"({"botao":"tarefas_concluir","feita":"sim","id":"a\"b"})");
  }

  void correio() {
    const auto c = lerCorreio(R"({"quando":1,"nao_lidas":7,"ultimas":[{"chave":"g1","de":"Loja","assunto":"Nota","data":5}]})");
    TEST_CHECK(c.certo && c.naoLidas == 7 && c.ultimas.size() == 1 && c.ultimas[0].chave == "g1");
    TEST_CHECK(!lerCorreio("").certo);
    TEST_CHECK(!lerCorreio("[]").certo);
  }
} // namespace

int main() {
  ::setenv("TZ", "America/Sao_Paulo", 1);
  ::tzset();
  agenda();
  tarefas();
  correio();
  return 0;
}
