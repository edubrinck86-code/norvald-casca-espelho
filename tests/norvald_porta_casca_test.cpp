// Norvald OS: a porta de Tarefas e Agenda, sem rede e sem conta (24/12/2026).

#include "shell/norvald/agenda_fonte_demo.h"
#include "shell/norvald/porta_casca.h"
#include "test_check.h"

#include <algorithm>
#include <nlohmann/json.hpp>

namespace ag = norvald::agenda;
using nlohmann::json;

int main() {
  const ag::Fuso sp = std::chrono::locate_zone("America/Sao_Paulo");
  const ag::Dia hoje = ag::dia(2026, 12, 21); // segunda
  ag::Servico agenda(std::make_unique<ag::FonteDemo>(sp, hoje), sp);

  std::string feito;
  norvald::porta::FonteDeTarefas t;
  t.pronta = true;
  t.listas = {{"L1", "Casa"}, {"L2", "Escritório"}};
  norvald::Tarefa luz;
  luz.listaId = "L1";
  luz.lista = "Casa";
  luz.id = "T1";
  luz.titulo = "pagar a luz";
  t.tarefas = {luz};
  t.criar = [&](const auto& l, const auto& titulo, const auto&, const auto& v) { feito = l + "|" + titulo + "|" + v; };
  t.concluir = [&](const auto& l, const auto& id, bool f) { feito = l + "|" + id + (f ? "|feita" : "|aberta"); };
  t.editar = [&](const auto& l, const auto& id, const norvald::tarefas::api::Edicao& e) {
    feito = l + "|" + id + "|" + e.titulo.value_or("-") + "|" + e.vence.value_or("-");
  };
  const auto pedir = [&](const json& p) { return json::parse(norvald::porta::atender(p.dump(), &agenda, t, hoje)); };
  const auto achar = [&](const char* dia, const std::string& titulo) {
    const auto r = pedir({{"botao", "agenda_ver"}, {"de", dia}});
    for (const auto& e : r["compromissos"]) {
      if (e["titulo"] == titulo) return e;
    }
    return json();
  };

  // tarefas
  TEST_CHECK(pedir({{"botao", "tarefas_ver"}})["tarefas"].size() == 1);
  TEST_CHECK(pedir({{"botao", "tarefas_criar"}, {"titulo", "comprar tinta"}, {"quando", "amanhã"}, {"lista", "escritorio"}})["certo"] == true);
  TEST_CHECK(feito == "L2|comprar tinta|2026-12-22");
  feito.clear();
  TEST_CHECK(pedir({{"botao", "tarefas_criar"}, {"titulo", "x"}, {"quando", "um dia desses"}})["certo"] == false);
  TEST_CHECK(pedir({{"botao", "tarefas_criar"}, {"titulo", "x"}, {"lista", "não existe"}})["certo"] == false);
  TEST_CHECK(pedir({{"botao", "tarefas_criar"}, {"titulo", 3}})["certo"] == false);
  TEST_CHECK(pedir({{"botao", "tarefas_concluir"}, {"id", "outra"}})["certo"] == false);
  TEST_CHECK(feito.empty()); // nada disso chegou ao Google
  TEST_CHECK(pedir({{"botao", "tarefas_concluir"}, {"id", "T1"}})["feita"] == true);
  TEST_CHECK(feito == "L1|T1|feita");
  TEST_CHECK(pedir({{"botao", "tarefas_mudar"}, {"id", "T1"}, {"quando", ""}})["certo"] == true);
  TEST_CHECK(feito == "L1|T1|-|"); // tirou só a data

  // convidados e descrição só saem quando pedidos
  {
    const json ano{{"botao", "agenda_ver"}, {"de", "2026-06-01"}, {"ate", "2027-06-01"}};
    auto com = ano;
    com["detalhes"] = true;
    const auto curto = pedir(ano)["compromissos"], longo = pedir(com)["compromissos"];
    TEST_CHECK(std::ranges::none_of(curto, [](const json& x) { return x.contains("quem_vai") || x.contains("descricao"); }));
    TEST_CHECK(std::ranges::any_of(longo, [](const json& x) { return !x["quem_vai"].empty() && x["quem_vai"][0] == "Pessoa A <a@exemplo.com>"; }));
  }

  // agenda: criar, passar de dia sem perder a hora, mudar a hora sem perder a duração
  TEST_CHECK(pedir({{"botao", "agenda_criar"}, {"titulo", "Oficina"}, {"quando", "28/12 15h às 16h30"}, {"local", "Centro"}})["dia"] == "2026-12-28");
  auto e = achar("2026-12-28", "Oficina");
  TEST_CHECK(e["inicio"] == "15:00" && e["fim"] == "16:30" && e["local"] == "Centro");
  TEST_CHECK(pedir({{"botao", "agenda_mudar"}, {"id", e["id"]}, {"quando", "29/12"}})["certo"] == true);
  e = achar("2026-12-29", "Oficina");
  TEST_CHECK(e["inicio"] == "15:00" && e["fim"] == "16:30");
  TEST_CHECK(pedir({{"botao", "agenda_mudar"}, {"id", e["id"]}, {"quando", "9h"}})["certo"] == true);
  e = achar("2026-12-29", "Oficina");
  TEST_CHECK(e["inicio"] == "09:00" && e["fim"] == "10:30");
  TEST_CHECK(pedir({{"botao", "agenda_criar"}, {"titulo", "Sem dia"}, {"quando", "15h"}})["erro"] == "Em que dia?");
  TEST_CHECK(pedir({{"botao", "agenda_ver"}, {"de", "2026-12-29"}, {"ate", "2026-12-28"}})["certo"] == false);

  TEST_CHECK(pedir({{"botao", "agenda_ver"}, {"de", "2030-01-01"}})["certo"] == false);

  // não há como excluir, e pedido estragado volta como frase
  TEST_CHECK(pedir({{"botao", "agenda_apagar"}, {"id", e["id"]}})["certo"] == false);
  TEST_CHECK(pedir({{"botao", "tarefas_apagar"}, {"id", "T1"}})["certo"] == false);
  TEST_CHECK(!achar("2026-12-29", "Oficina").is_null());
  TEST_CHECK(json::parse(norvald::porta::atender("lixo", &agenda, t, hoje))["certo"] == false);
  TEST_CHECK(json::parse(norvald::porta::atender("[1]", &agenda, t, hoje))["certo"] == false);
  t.pronta = false;
  TEST_CHECK(pedir({{"botao", "tarefas_ver"}})["certo"] == false); // nunca lista vazia no lugar de "não li"
  TEST_CHECK(json::parse(norvald::porta::atender(R"({"botao":"agenda_ver"})", nullptr, t, hoje))["certo"] == false);
  return 0;
}
