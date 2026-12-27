// Norvald OS: pedidos e respostas do Google Tasks (respostas falsas) e a origem, que não sai do computador.
#include "shell/norvald/google_tarefas_api.h"
#include "shell/norvald/tarefas_origens.h"
#include "tests/test_check.h"

#include <cstdlib>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>

namespace api = norvald::tarefas::api;

int main() {
  {
    const auto p = api::lerListas(R"({"items":[{"id":"l1","title":"Casa"}],"nextPageToken":"abc"})");
    TEST_CHECK(p && p->itens.size() == 1 && p->itens[0].nome == "Casa" && p->proxima == "abc");
  }
  {
    const auto p = api::lerTarefas(
        R"({"items":[{"id":"t1","title":"Luz","notes":"n","due":"2026-12-03T00:00:00.000Z","status":"completed",
            "completed":"2026-12-02T10:00:00.000Z","position":"0001","parent":"t0"}]})",
        {"l1", "Casa"});
    TEST_CHECK(p && p->itens.size() == 1);
    const auto& t = p->itens[0];
    TEST_CHECK(t.listaId == "l1" && t.lista == "Casa" && t.id == "t1" && t.vence == "2026-12-03");
    TEST_CHECK(t.feita && t.posicao == "0001" && t.pai == "t0" && t.origem.empty());
  }
  TEST_CHECK(api::lerTarefas("{}", {"l", "L"}).has_value());
  TEST_CHECK(!api::lerTarefas("<html>", {"l", "L"}).has_value());
  TEST_CHECK(!api::lerListas("[1]").has_value());
  TEST_CHECK(api::lerId(R"({"id":"t9"})") == "t9");
  TEST_CHECK(api::lerId("erro").empty());

  {
    const auto j = nlohmann::json::parse(api::corpoDeCriar("Luz", "", "2026-12-03"));
    TEST_CHECK(j.at("title") == "Luz" && j.at("due") == "2026-12-03T00:00:00.000Z" && !j.contains("notes"));
  }
  {
    api::Edicao e;
    e.vence = "";
    const auto j = nlohmann::json::parse(api::corpoDeEditar(e));
    TEST_CHECK(j.size() == 1 && j.at("due").is_null());
  }
  TEST_CHECK(nlohmann::json::parse(api::corpoDeConcluir(false)).at("completed").is_null());
  TEST_CHECK(api::urlDeMover("l1", "t1", "", "", "") == std::string(api::kBase) + "/lists/l1/tasks/t1/move");
  TEST_CHECK(api::urlDeMover("l1", "t1", "l2", "", "t0").ends_with("/move?destinationTasklist=l2&previous=t0"));

  // a origem: só link norvald://, guardado como veio, e sobrevive a fechar e abrir
  const std::string link = "norvald://exemplo/pasta/a.pdf#3:2?v=1&t=um%20trecho";
  const auto pasta = std::filesystem::temp_directory_path() / ("tarefas-origens-" + std::to_string(std::rand()));
  const auto arquivo = pasta / "origens.json";
  {
    norvald::tarefas::Origens o;
    o.abrir(arquivo);
    o.definir("t1", link);
    o.definir("t2", "https://exemplo.invalid/x");
    TEST_CHECK(o.de("t1") == link);
    TEST_CHECK(o.de("t2").empty());
  }
  {
    norvald::tarefas::Origens o;
    o.abrir(arquivo);
    TEST_CHECK(o.de("t1") == link);
    o.trocarId("t1", "t1b");
    TEST_CHECK(o.de("t1").empty() && o.de("t1b") == link);
    o.definir("t1b", "");
  }
  {
    norvald::tarefas::Origens o;
    o.abrir(arquivo);
    TEST_CHECK(o.de("t1b").empty());
  }
  std::filesystem::remove_all(pasta);
  return 0;
}
