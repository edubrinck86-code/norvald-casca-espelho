#include "apps/app_cofre.h"
#include "apps/programa_app.h"

int main(int argc, char** argv) {
  using namespace norvald::apps;
  const FichaApp ficha{
      .id = "norvald-cofre", .barramento = "br.com.norvald.Cofre", .titulo = "Cofre", .guardaSegredo = true
  };
  return ProgramaApp::principal(
      argc, argv, ficha, [](NucleoApp& nucleo, bool residente, const ProgramaApp::PedirJanela& pedir) {
        auto app = std::make_unique<AppCofre>(nucleo, residente);
        app->pedirJanela = pedir;
        return app;
      }
  );
}
