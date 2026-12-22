// 18/12/2026: saúde e ciclos lidos do sysfs (árvore falsa em /tmp).
#include "shell/norvald/bateria_saude.h"

#include <cassert>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

static void escrever(const fs::path& p, const std::string& t) { std::ofstream(p) << t << "\n"; }

int main() {
  const fs::path raiz = fs::temp_directory_path() / "norvald-bateria-test";
  fs::remove_all(raiz);
  fs::create_directories(raiz / "BAT0");
  fs::create_directories(raiz / "AC");
  fs::create_directories(raiz / "hidpp_battery_0");
  escrever(raiz / "AC/type", "Mains");
  escrever(raiz / "hidpp_battery_0/type", "Battery");
  escrever(raiz / "hidpp_battery_0/scope", "Device");
  escrever(raiz / "BAT0/type", "Battery");
  escrever(raiz / "BAT0/energy_full", "45000000");
  escrever(raiz / "BAT0/energy_full_design", "50000000");
  escrever(raiz / "BAT0/cycle_count", "86");

  auto s = norvald::BateriaSaude::ler(raiz.string());
  assert(s.saudePorcento == 90 && s.ciclos == 86);
  assert(s.descricao() == "90% da capacidade de fábrica \xC2\xB7 86 ciclos");

  // em carga (µAh) e sem contagem de ciclos (kernel devolve 0)
  fs::remove(raiz / "BAT0/energy_full");
  fs::remove(raiz / "BAT0/energy_full_design");
  escrever(raiz / "BAT0/charge_full", "3000000");
  escrever(raiz / "BAT0/charge_full_design", "4000000");
  escrever(raiz / "BAT0/cycle_count", "0");
  s = norvald::BateriaSaude::ler(raiz.string());
  assert(s.saudePorcento == 75 && !s.ciclos.has_value());
  assert(s.descricao() == "75% da capacidade de fábrica");

  // sem bateria do sistema (só o mouse): nada conhecido
  fs::remove_all(raiz / "BAT0");
  assert(!norvald::BateriaSaude::ler(raiz.string()).conhecida());
  assert(!norvald::BateriaSaude::ler("/pasta/que/nao/existe").conhecida());
  fs::remove_all(raiz);
  return 0;
}
