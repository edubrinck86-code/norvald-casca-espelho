// Norvald OS (22/12/2026): o menu de encaixe não pode sair da tela nem encaixar a janela errada.
#include "shell/norvald/encaixe_lugares.h"
#include "tests/test_check.h"

#include <nlohmann/json.hpp>

using namespace norvald::encaixe;

int main() {
  const auto janelas = nlohmann::json::parse(R"([
    {"id":1,"type":"toplevel","mapped":true,"minimized":false,"app-id":"norvald.arquivos","output-name":"A",
     "last-focus-timestamp":10,"geometry":{"x":100,"y":50,"width":800,"height":600}},
    {"id":2,"type":"toplevel","mapped":true,"minimized":false,"app-id":"norvald.arquivos","output-name":"B",
     "last-focus-timestamp":1790000000000000000,"geometry":{"x":20,"y":30,"width":800,"height":600}},
    {"id":3,"type":"toplevel","mapped":true,"minimized":true,"app-id":"outro","output-name":"A",
     "last-focus-timestamp":30,"geometry":{"x":0,"y":0,"width":1,"height":1}},
    {"id":4,"type":"desktop-environment","mapped":true,"minimized":false,"app-id":"noctalia-bar","output-name":"A",
     "geometry":{"x":0,"y":0,"width":1,"height":1}},
    {"id":5,"type":"toplevel","mapped":true,"minimized":false,"app-id":"solta","output-name":"","geometry":{"x":0,"y":0}}
  ])");
  // duas do mesmo app: vale a que teve foco por último
  const auto a = porApp(janelas, "norvald.arquivos");
  TEST_CHECK(a.has_value() && a->id == 2 && a->saida == "B" && a->x == 20 && a->y == 30);
  TEST_CHECK(porId(janelas, 1).has_value() && porId(janelas, 1)->saida == "A");
  // minimizada, peça da casca, sem tela, inexistente: nada a encaixar
  TEST_CHECK(!porApp(janelas, "outro").has_value());
  TEST_CHECK(!porId(janelas, 3).has_value());
  TEST_CHECK(!porId(janelas, 4).has_value());
  TEST_CHECK(!porId(janelas, 5).has_value());
  TEST_CHECK(!porId(janelas, 9).has_value());
  TEST_CHECK(!porApp(nlohmann::json::object(), "x").has_value());

  // centrado sob o botão
  auto p = cantoDoMenu(600, 60, 86, 240, 76, 1280, 800, 4, 8);
  TEST_CHECK(p.x == 480 && p.y == 90);
  // nas laterais não sai da tela
  p = cantoDoMenu(1270, 60, 86, 240, 76, 1280, 800, 4, 8);
  TEST_CHECK(p.x == 1280 - 240 - 8);
  p = cantoDoMenu(10, 60, 86, 240, 76, 1280, 800, 4, 8);
  TEST_CHECK(p.x == 8);
  // sem espaço embaixo, abre para cima
  p = cantoDoMenu(600, 740, 766, 240, 76, 1280, 800, 4, 8);
  TEST_CHECK(p.y == 740 - 4 - 76);

  TEST_CHECK(metodo(Lugar::Esquerda) == "grid/slot_l");
  TEST_CHECK(metodo(Lugar::BaixoDireita) == "grid/slot_br");
  TEST_CHECK(metodo(Lugar::Inteira) == "grid/slot_c");
  return 0;
}
