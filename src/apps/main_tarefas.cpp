#include "apps/app_tarefas.h"
#include "apps/programa_app.h"

int main(int argc, char** argv) {
  using namespace norvald::apps;
  const FichaApp ficha{.id = "norvald-tarefas", .barramento = "br.com.norvald.Tarefas", .titulo = "Tarefas"};
  return ProgramaApp::principal(argc, argv, ficha, [&ficha](NucleoApp& nucleo, bool, const ProgramaApp::PedirJanela&) {
    return std::make_unique<AppTarefas>(nucleo, ficha);
  });
}
