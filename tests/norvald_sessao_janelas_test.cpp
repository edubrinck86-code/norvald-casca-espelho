// 22/12/2026: reabrir os apps onde estavam. As janelas e telas são as do IPC do Wayfire 0.9, medidas em tela invisível.
#include "shell/norvald/sessao_janelas.h"

#include <cassert>
#include <cstdio>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <unistd.h>

using namespace norvald;
using namespace norvald::sessao;
using nlohmann::json;

namespace {
  json tela(int id, const char* nome, int l, int a, int cx = 0, int cy = 0) {
    return {{"id", id}, {"name", nome}, {"geometry", {{"x", 0}, {"y", 0}, {"width", l}, {"height", a}}},
            {"workspace", {{"x", cx}, {"y", cy}, {"grid_width", 4}, {"grid_height", 4}}}};
  }
  json janela(int id, const char* app, const char* saida, int x, int y, int l, int a, int bordas = 0, bool min = false) {
    return {{"id", id}, {"app-id", app}, {"title", "segredo do documento"}, {"role", "toplevel"}, {"mapped", true},
            {"parent", -1}, {"output-name", saida}, {"tiled-edges", bordas}, {"minimized", min},
            {"geometry", {{"x", x}, {"y", y}, {"width", l}, {"height", a}}}};
  }
} // namespace

int main() {
  // o workspace sai da posição da janela em relação ao que está à vista
  const auto saidas = lerSaidas(json::array({tela(1, "eDP-1", 1600, 1000, 2, 0), tela(3, "HDMI-A-2", 1920, 1080)}));
  assert(saidas.size() == 2 && saidas[0].coluna == 2);
  auto dialogo = janela(9, "foot", "eDP-1", 0, 0, 100, 100);
  dialogo["parent"] = 8;
  auto painel = janela(10, "noctalia", "eDP-1", 0, 0, 100, 100);
  painel["role"] = "desktop-environment";
  const auto lidas = lerJanelas(
      json::array({janela(12, "dois", "eDP-1", 0, 46, 1600, 872, 15), janela(8, "tres", "eDP-1", -2749, 219, 698, 526, 0, true),
                   janela(10, "um", "eDP-1", -1500, 120, 500, 396), dialogo, painel}),
      saidas
  );
  assert(lidas.size() == 3); // diálogo e painel da casca ficam de fora
  assert(lidas[0].app == "tres" && lidas[0].coluna == 0 && lidas[0].x == 451 && lidas[0].minimizada);
  assert(lidas[1].app == "um" && lidas[1].coluna == 1 && lidas[1].x == 100 && lidas[1].y == 120);
  assert(lidas[2].app == "dois" && lidas[2].coluna == 2 && lidas[2].x == 0 && lidas[2].bordas == 15);

  // arquivo: ida e volta, sem título de janela
  const auto texto = paraJson(lidas).dump();
  assert(!texto.contains("segredo") && !texto.contains("title"));
  assert(mesmoRetrato(deJson(json::parse(texto)), lidas));
  assert(deJson(json(nullptr)).empty() && deJson(json::parse(R"({"janelas":[{"app":3},7,{"app":"x"}]})")).empty());

  // posição a pedir: solta volta ao ponto; encaixada usa o tamanho medido agora; tela menor traz para dentro
  auto p = posicao(lidas[1], saidas[0], {});
  assert(p["x"] == 100 - 1600 && p["y"] == 120 && p["width"] == 500 && p["height"] == 396);
  Janela medida;
  medida.largura = 1280;
  medida.altura = 670;
  medida.y = 46;
  const Saida outra{.id = 1, .nome = "eDP-1", .largura = 1280, .altura = 800, .coluna = 0, .linha = 0};
  p = posicao(lidas[2], outra, medida);
  assert(p["x"] == 2560 && p["y"] == 46 && p["width"] == 1280 && p["height"] == 670);
  Janela longe = lidas[1];
  longe.coluna = 0;
  longe.x = 1500;
  assert(posicao(longe, outra, {})["x"] == 1280 - 500);
  assert(std::string(encaixeDe(15)) == "grid/slot_c" && std::string(encaixeDe(7)) == "grid/slot_l" && encaixeDe(0) == nullptr);

  // maximizada por baixo do dock: acerta o tamanho e fica no workspace 3 (antes pulava para o que estava à vista)
  auto t = tela(1, "eDP-1", 1600, 1000);
  t["workarea"] = {{"x", 0}, {"y", 46}, {"width", 1600}, {"height", 872}};
  auto cheia = janela(4, "video", "eDP-1", 0, 0, 1600, 1000, 15);
  cheia["fullscreen"] = true;
  const auto acertos = acertosDeMaximizada(
      json::array({janela(1, "a", "eDP-1", 3200, 0, 1600, 1000, 15), janela(2, "b", "eDP-1", 1600, 46, 1600, 872, 15),
                   janela(3, "c", "eDP-1", 10, 10, 300, 300), cheia}),
      json::array({t})
  );
  assert(acertos.size() == 1 && acertos[0]["id"] == 1 && acertos[0]["geometry"]["x"] == 3200);
  assert(acertos[0]["geometry"]["y"] == 46 && acertos[0]["geometry"]["height"] == 872);

  // cada janela toma um lugar só; duas do mesmo app tomam os dois
  std::vector<Janela> faltam(3);
  faltam[0].app = "foot";
  faltam[0].coluna = 1;
  faltam[1].app = "leitor";
  faltam[2].app = "foot";
  faltam[2].coluna = 3;
  assert(tomarLugar(faltam, "foot")->coluna == 1 && tomarLugar(faltam, "foot")->coluna == 3);
  assert(!tomarLugar(faltam, "foot") && faltam.size() == 1);

  // um por app, sites do Chrome por último
  std::vector<Janela> abertas(4);
  abertas[0].app = "chrome-web.exemplo.com__-Default";
  abertas[1].app = "foot";
  abertas[2].app = "google-chrome";
  abertas[3].app = "foot";
  assert((appsAAbrir(abertas) == std::vector<std::string>{"foot", "google-chrome", "chrome-web.exemplo.com__-Default"}));

  // o que o Wayfire já abre na partida não se abre de novo
  const char* ini = "[core]\nplugins = kanshi-falso\n[autostart]\n#x = foot\n3_app = sh -c 'sleep 3; exec claude-desktop'\n[input]\n";
  assert(jaNaPartida("/usr/bin/claude-desktop %U", ini) && !jaNaPartida("claude", ini));
  assert(!jaNaPartida("foot", ini) && !jaNaPartida("sh -c x", ini) && !jaNaPartida("kanshi-falso", ini));

  // a escolha: sem arquivo, ligada
  const std::string arquivo = std::filesystem::temp_directory_path() / ("nv-sessao-" + std::to_string(::getpid())) / "s.json";
  assert(SessaoJanelas::lerAtiva(arquivo));
  assert(SessaoJanelas::gravarAtiva(false, arquivo) && !SessaoJanelas::lerAtiva(arquivo));
  assert(SessaoJanelas::gravarAtiva(true, arquivo) && SessaoJanelas::lerAtiva(arquivo));
  std::filesystem::remove_all(std::filesystem::path(arquivo).parent_path());
  std::puts("ok");
}
