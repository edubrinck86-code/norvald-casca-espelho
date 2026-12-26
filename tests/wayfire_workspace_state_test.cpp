#include "compositors/wayfire/wayfire_workspace_state.h"
#include "tests/test_check.h"

#include <nlohmann/json.hpp>

using compositors::wayfire::WayfireWorkspaceState;
using nlohmann::json;

namespace {

  // Formato real do window-rules/list-outputs do Wayfire 0.9 (dois monitores, grade 4x1).
  json outputs(int curX, int curY = 0, int gridW = 4, int gridH = 1) {
    auto out = [&](int id, const char* name, int w, int h, int x) {
      return json{
          {"id", id},
          {"name", name},
          {"geometry", {{"x", x}, {"y", 0}, {"width", w}, {"height", h}}},
          {"workspace", {{"grid_width", gridW}, {"grid_height", gridH}, {"x", curX}, {"y", curY}}},
          {"wset-index", id},
      };
    };
    return json::array({out(1, "eDP-1", 2560, 1600, 0), out(3, "HDMI-A-2", 1920, 1080, 2560)});
  }

  json view(int id, const char* app, const char* output, int x, int y, int w, int h, const char* type = "toplevel") {
    return {
        {"id", id},        {"app-id", app},     {"title", app},        {"type", type},
        {"mapped", true},  {"output-name", output}, {"minimized", false}, {"sticky", false},
        {"geometry", {{"x", x}, {"y", y}, {"width", w}, {"height", h}}},
    };
  }

} // namespace

int main() {
  WayfireWorkspaceState state;
  TEST_CHECK(state.empty());
  TEST_CHECK(!state.applyOutputs(json::object()));
  TEST_CHECK(!state.applyViews(json::object()));

  // Grade 4x1, espaço atual 0; janela na própria tela, outra no espaço 2 (à direita da vista atual).
  TEST_CHECK(state.applyOutputs(outputs(0)));
  TEST_CHECK(state.applyViews(json::array({
      view(14, "claude", "HDMI-A-2", 0, 44, 1920, 952),
      view(15, "arquivos", "HDMI-A-2", 1920 + 100, 200, 800, 600),
      view(7, "noctalia-bar-main", "eDP-1", 0, 4, 2560, 44, "panel"),
  })));
  auto hdmi = state.forOutput("HDMI-A-2");
  TEST_CHECK(hdmi.size() == 4);
  TEST_CHECK(hdmi[0].name == "1" && hdmi[0].id == "1" && hdmi[0].active && hdmi[0].occupied);
  TEST_CHECK(hdmi[1].name == "2" && !hdmi[1].active && hdmi[1].occupied);
  TEST_CHECK(!hdmi[2].occupied && !hdmi[3].occupied);
  TEST_CHECK(hdmi[3].coordinates == (std::vector<std::uint32_t>{3, 0}) && hdmi[3].index == 3);
  // Painel não conta como janela: o eDP-1 está vazio.
  for (const auto& ws : state.forOutput("eDP-1")) {
    TEST_CHECK(!ws.occupied);
  }
  TEST_CHECK(state.all().size() == 8);
  TEST_CHECK(state.forOutput("nao-existe").empty());

  // A geometria é relativa ao espaço atual: com o espaço 2 ativo, a janela em x=0 está no espaço 2 e a que
  // estava à direita passa ao 3 (mesma regra de get_view_main_workspace do Wayfire).
  TEST_CHECK(state.applyOutputs(outputs(1)));
  hdmi = state.forOutput("HDMI-A-2");
  TEST_CHECK(!hdmi[0].active && hdmi[1].active);
  TEST_CHECK(hdmi[1].occupied && hdmi[2].occupied && !hdmi[0].occupied);
  // Janela à esquerda da vista (centro negativo) vai ao espaço anterior; fora da grade, limita na borda.
  TEST_CHECK(state.applyViews(json::array({
      view(20, "esq", "HDMI-A-2", -1920, 0, 1920, 1080),
      view(21, "fora", "HDMI-A-2", 99999, 0, 100, 100),
  })));
  hdmi = state.forOutput("HDMI-A-2");
  TEST_CHECK(hdmi[0].occupied && !hdmi[1].occupied && hdmi[3].occupied);

  // Janela fixa (sticky) aparece em todos os espaços: não conta como ocupação de nenhum.
  auto sticky = view(30, "relogio", "HDMI-A-2", 0, 0, 100, 100);
  sticky["sticky"] = true;
  TEST_CHECK(state.applyViews(json::array({sticky})));
  for (const auto& ws : state.forOutput("HDMI-A-2")) {
    TEST_CHECK(!ws.occupied);
  }

  // Minimizada continua pertencendo ao espaço dela; app ids por espaço sem repetir.
  auto minimized = view(31, "arquivos", "HDMI-A-2", 0, 0, 800, 600);
  minimized["minimized"] = true;
  TEST_CHECK(state.applyViews(json::array({minimized, view(32, "arquivos", "HDMI-A-2", 10, 10, 800, 600)})));
  TEST_CHECK(state.forOutput("HDMI-A-2")[1].occupied);
  const auto apps = state.appIdsByWorkspace("HDMI-A-2");
  TEST_CHECK(apps.size() == 1 && apps.at("2").size() == 1 && apps.at("2")[0] == "arquivos");
  const auto windows = state.workspaceWindows("HDMI-A-2");
  TEST_CHECK(windows.size() == 2 && windows[0].windowId == "31" && windows[0].workspaceKey == "2");

  // Grade 2x2: nomes em ordem de linha e coordenadas de volta.
  TEST_CHECK(state.applyOutputs(outputs(1, 1, 2, 2)));
  const auto grid = state.forOutput("eDP-1");
  TEST_CHECK(grid.size() == 4 && grid[3].active && grid[3].name == "4");
  TEST_CHECK(state.coordinatesOf("eDP-1", "3") == (std::pair<std::uint32_t, std::uint32_t>{0, 1}));
  TEST_CHECK(!state.coordinatesOf("eDP-1", "5").has_value());
  TEST_CHECK(!state.coordinatesOf("eDP-1", "0").has_value());
  TEST_CHECK(!state.coordinatesOf("eDP-1", "abc").has_value());
  TEST_CHECK(!state.coordinatesOf("outra", "1").has_value());
  TEST_CHECK(state.outputId("HDMI-A-2") == std::optional<std::int64_t>(3));
  TEST_CHECK(!state.outputId("x").has_value());
  TEST_CHECK(state.firstOutputName() == std::optional<std::string>("eDP-1"));

  // Entradas malformadas não derrubam: itens sem id/nome são ignorados.
  TEST_CHECK(state.applyOutputs(json::array({json::object(), "x", json{{"id", 5}}})));
  TEST_CHECK(state.empty());

  // Eventos.
  TEST_CHECK(WayfireWorkspaceState::isRelevantEvent("wset-workspace-changed"));
  TEST_CHECK(WayfireWorkspaceState::isRelevantEvent("view-mapped"));
  TEST_CHECK(!WayfireWorkspaceState::isRelevantEvent("view-title-changed"));
  TEST_CHECK(!WayfireWorkspaceState::isRelevantEvent("view-focused"));

  // Arrastar uma janela dentro do mesmo espaço não pede releitura; cruzar a borda pede.
  WayfireWorkspaceState drag;
  TEST_CHECK(drag.applyOutputs(outputs(0)));
  TEST_CHECK(drag.applyViews(json::array({view(40, "foot", "HDMI-A-2", 100, 100, 400, 300)})));
  auto geo = [&](int x) {
    return json{{"event", "view-geometry-changed"}, {"view", view(40, "foot", "HDMI-A-2", x, 100, 400, 300)}};
  };
  TEST_CHECK(!drag.eventChangesPlacement(geo(300)));
  TEST_CHECK(drag.eventChangesPlacement(geo(1900)));
  TEST_CHECK(drag.eventChangesPlacement(json{{"event", "view-mapped"}}));
  TEST_CHECK(drag.eventChangesPlacement(
      json{{"event", "view-geometry-changed"}, {"view", view(99, "nova", "HDMI-A-2", 0, 0, 10, 10)}}
  ));
  TEST_CHECK(!drag.eventChangesPlacement(
      json{{"event", "view-geometry-changed"}, {"view", view(7, "bar", "eDP-1", 0, 0, 10, 10, "panel")}}
  ));
  return 0;
}
