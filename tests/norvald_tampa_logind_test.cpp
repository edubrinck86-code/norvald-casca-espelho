// 18/12/2026: drop-in do logind para a tampa (Energia e Telas).
#include "shell/norvald/tampa_logind.h"

#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

int main() {
  using namespace norvald;

  // padrão do logind quando não há arquivo: suspende; com monitor, ignora
  const TampaLogind semArquivo("/tmp/norvald-nao-existe-tampa.conf");
  assert(semArquivo.ler() == ConfigTampa{});
  assert(ConfigTampa{}.aoFechar == AcaoTampa::Suspender && ConfigTampa{}.comMonitor == AcaoTampa::Ignorar);

  // ida e volta das quatro combinações
  for (auto a : {AcaoTampa::Suspender, AcaoTampa::Ignorar}) {
    for (auto m : {AcaoTampa::Suspender, AcaoTampa::Ignorar}) {
      const ConfigTampa c{a, m};
      assert(TampaLogind::interpretar(TampaLogind::gerar(c)) == c);
    }
  }
  const auto txt = TampaLogind::gerar({AcaoTampa::Ignorar, AcaoTampa::Suspender});
  assert(txt.find("HandleLidSwitch=ignore\n") != std::string::npos);
  assert(txt.find("HandleLidSwitchExternalPower=ignore\n") != std::string::npos);
  assert(txt.find("HandleLidSwitchDocked=suspend\n") != std::string::npos);

  // comentário, espaço e outra seção não confundem; só vale [Login]
  const auto c = TampaLogind::interpretar("# x\n[Other]\nHandleLidSwitch=ignore\n[Login]\n HandleLidSwitchDocked = suspend \n");
  assert(c.aoFechar == AcaoTampa::Suspender && c.comMonitor == AcaoTampa::Suspender);

  // lê do disco e prepara o comando de instalação
  const std::string arq = "/tmp/norvald-tampa-test.conf";
  { std::ofstream(arq) << TampaLogind::gerar({AcaoTampa::Ignorar, AcaoTampa::Ignorar}); }
  const TampaLogind t(arq);
  assert(t.ler() == (ConfigTampa{AcaoTampa::Ignorar, AcaoTampa::Ignorar}));
  const auto args = t.prepararAplicacao({AcaoTampa::Suspender, AcaoTampa::Suspender}, "/tmp");
  assert(args.size() == 7 && args[0] == "pkexec" && args[5] == "/tmp/norvald-tampa.conf" && args[6] == arq);
  std::ifstream f("/tmp/norvald-tampa.conf");
  std::string tudo((std::istreambuf_iterator<char>(f)), {});
  assert(TampaLogind::interpretar(tudo) == (ConfigTampa{AcaoTampa::Suspender, AcaoTampa::Suspender}));
  assert(t.prepararAplicacao({}, "/pasta/que/nao/existe").empty());
  std::remove(arq.c_str());
  std::remove("/tmp/norvald-tampa.conf");
  return 0;
}
