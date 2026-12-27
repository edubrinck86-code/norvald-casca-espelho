// 18/12/2026: economia automática de bateria (decisão pura e arquivo de escolha).
#include "shell/norvald/economia_bateria.h"

#include <cassert>
#include <cstdio>

int main() {
  using norvald::EconomiaBateria;
  using E = EconomiaBateria::Entrada;

  const auto entrada = [](double pct, bool naBateria, const char* perfil) {
    E e;
    e.ativa = true;
    e.presente = true;
    e.naBateria = naBateria;
    e.percentual = pct;
    e.perfilAtivo = perfil;
    e.temEconomia = true;
    return e;
  };

  // acima do limite ou na tomada: nada
  EconomiaBateria a;
  assert(!a.decidir(entrada(50, true, "balanced")));
  assert(!a.decidir(entrada(10, false, "balanced")));

  // 20% na bateria: força Economia; depois volta ao perfil de antes ao ligar na tomada
  assert(a.decidir(entrada(20, true, "performance")) == "power-saver");
  assert(!a.decidir(entrada(19, true, "performance")));  // o D-Bus ainda não refletiu: não é a pessoa mexendo
  assert(!a.decidir(entrada(19, true, "power-saver")));
  assert(a.decidir(entrada(25, false, "power-saver")) == "performance");
  assert(!a.decidir(entrada(26, false, "performance")));

  // desligou a opção com a bateria baixa: devolve
  EconomiaBateria b;
  assert(b.decidir(entrada(15, true, "balanced")) == "power-saver");
  assert(!b.decidir(entrada(15, true, "power-saver")));
  E off = entrada(14, true, "power-saver");
  off.ativa = false;
  assert(b.decidir(off) == "balanced");

  // a pessoa troca à mão: respeita e não força de novo até carregar
  EconomiaBateria c;
  assert(c.decidir(entrada(15, true, "balanced")) == "power-saver");
  assert(!c.decidir(entrada(15, true, "power-saver")));
  assert(!c.decidir(entrada(14, true, "balanced")));
  assert(!c.decidir(entrada(13, true, "balanced")));
  assert(!c.decidir(entrada(60, false, "balanced")));       // carregou: a recusa acaba
  assert(c.decidir(entrada(18, true, "balanced")) == "power-saver");

  // sem o perfil, sem bateria ou já em Economia: nada
  EconomiaBateria d;
  E sem = entrada(5, true, "balanced");
  sem.temEconomia = false;
  assert(!d.decidir(sem));
  sem = entrada(5, true, "power-saver");
  assert(!d.decidir(sem));
  sem = entrada(5, true, "balanced");
  sem.presente = false;
  assert(!d.decidir(sem));

  // arquivo da escolha
  const std::string arq = "/tmp/norvald-energia-test/energia.json";
  assert(!EconomiaBateria::lerAtiva(arq));
  assert(EconomiaBateria::gravarAtiva(true, arq));
  assert(EconomiaBateria::lerAtiva(arq));
  assert(EconomiaBateria::gravarAtiva(false, arq));
  assert(!EconomiaBateria::lerAtiva(arq));
  std::remove(arq.c_str());
  return 0;
}
