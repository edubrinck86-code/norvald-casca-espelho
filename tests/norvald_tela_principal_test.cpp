// 22/12/2026: tela principal. Os casos são os do os/partida/testar-telas.sh: as duas regras têm de dar o mesmo.
#include "shell/norvald/tela_principal.h"

#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <unistd.h>

using namespace norvald::telas;

namespace {
  Monitor tela(const char* nome, bool ativo = true) {
    Monitor m;
    m.nome = nome;
    m.ativo = ativo;
    return m;
  }
} // namespace

int main() {
  const auto v = [](std::vector<Monitor> m, const char* escolha) { return TelaPrincipal::valendo(m, escolha); };
  assert(v({tela("eDP-1"), tela("HDMI-A-2")}, "") == "eDP-1");
  assert(v({tela("eDP-1"), tela("HDMI-A-2")}, "HDMI-A-2") == "HDMI-A-2");
  assert(v({tela("eDP-1"), tela("DP-1"), tela("HDMI-A-2", false)}, "HDMI-A-2") == "DP-1");
  assert(v({tela("eDP-1"), tela("HDMI-A-2", false)}, "HDMI-A-2") == "eDP-1");
  assert(v({tela("eDP-1", false), tela("HDMI-A-2")}, "") == "HDMI-A-2");
  assert(v({tela("eDP-1", false), tela("HDMI-A-2")}, "eDP-1") == "HDMI-A-2");
  assert(v({}, "eDP-1").empty());

  const std::string arquivo = std::filesystem::temp_directory_path() / ("nv-principal-" + std::to_string(::getpid()));
  const TelaPrincipal t(arquivo, "/bin/sh");
  assert(t.disponivel() && t.escolhida().empty());
  std::ofstream(arquivo) << "HDMI-A-2\n";
  assert(t.escolhida() == "HDMI-A-2");
  std::ofstream(arquivo) << "../../x; rm\n";
  assert(t.escolhida().empty());
  std::filesystem::remove(arquivo);
  assert((t.comando("eDP-1") == std::vector<std::string>{"pkexec", "/bin/sh", "eDP-1"}));
  assert(t.comando("").empty() && t.comando("-x").empty() && t.comando("a b").empty());
  assert(!TelaPrincipal(arquivo, "/nao/existe").disponivel());
  std::puts("ok");
}
