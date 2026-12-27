// 18/12/2026: o teste do microfone passa por Gravando e Tocando e sempre volta a Parado.
#include "shell/norvald/teste_microfone.h"

#include <cassert>
#include <vector>

int main() {
  using norvald::TesteMicrofone;
  using Fase = TesteMicrofone::Fase;

  const auto g = TesteMicrofone::comandoGravar("/tmp/x.wav");
  assert(g[0] == "timeout" && g[4] == "pw-record" && g.back() == "/tmp/x.wav");
  assert(TesteMicrofone::comandoTocar("/tmp/x.wav") == (std::vector<std::string>{"pw-play", "/tmp/x.wav"}));

  // caminho feliz: o executor guarda o fim para a gente soltar passo a passo
  std::vector<std::string> comandos;
  TesteMicrofone::Terminou pendente;
  TesteMicrofone t([&](std::vector<std::string> args, TesteMicrofone::Terminou fim) {
    comandos.push_back(args[0]);
    pendente = fim;
  }, "/tmp/norvald-teste-mic-test.wav");
  // copia antes de chamar: o executor troca "pendente" por dentro, e destruir o callback em execução seria erro
  const auto soltar = [&](int codigo) { auto f = pendente; f(codigo); };
  std::vector<Fase> vistas;
  assert(t.iniciar([&] { vistas.push_back(t.fase()); }));
  assert(t.fase() == Fase::Gravando);
  assert(!t.iniciar(nullptr)); // não empilha dois testes
  soltar(124);               // o timeout encerrou: normal
  assert(t.fase() == Fase::Tocando);
  soltar(0);
  assert(t.fase() == Fase::Parado && t.erro().empty());
  assert((vistas == std::vector<Fase>{Fase::Gravando, Fase::Tocando, Fase::Parado}));
  assert(comandos.size() == 2 && comandos[1] == "pw-play");

  // falha ao gravar: não toca, avisa, e dá para tentar de novo
  comandos.clear();
  assert(t.iniciar(nullptr));
  soltar(127);
  assert(t.fase() == Fase::Parado && !t.erro().empty() && comandos.size() == 1);
  assert(t.iniciar(nullptr));
  assert(t.erro().empty());
  soltar(1);
  assert(t.fase() == Fase::Parado);
  return 0;
}
