#include "apps/app_agenda.h"
#include "apps/programa_app.h"

int main(int argc, char** argv) {
  using namespace norvald::apps;
  const FichaApp ficha{.id = "norvald-agenda", .barramento = "br.com.norvald.Agenda", .titulo = "Agenda"};
  return ProgramaApp::principal(argc, argv, ficha, [](NucleoApp& nucleo, bool, const ProgramaApp::PedirJanela&) {
    return std::make_unique<AppAgenda>(nucleo);
  });
}
