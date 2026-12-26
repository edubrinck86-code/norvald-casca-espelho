// 18/12/2026: lista de aparelhos da página Som.
#include "shell/norvald/som_aparelhos.h"

#include <cassert>

int main() {
  using norvald::ListaAparelhos;
  using norvald::SomAparelhos;

  AudioNode alto;
  alto.id = 40;
  alto.name = "alsa_output.pci.analog";
  alto.description = "Alto-falantes internos";
  alto.mediaClass = "Audio/Sink";
  alto.isDefault = true;
  AudioNode hdmi;
  hdmi.id = 41;
  hdmi.description = "HDMI";
  hdmi.mediaClass = "Audio/Sink";
  hdmi.available = false; // cabo desligado
  AudioNode fone;
  fone.id = 42;
  fone.description = "Fone";
  fone.mediaClass = "Audio/Sink";
  AudioNode programa;
  programa.id = 90;
  programa.description = "Firefox";
  programa.mediaClass = "Stream/Output/Audio";

  const auto l = SomAparelhos::montar({alto, hdmi, fone, programa});
  assert(l.nomes.size() == 2);
  assert(l.nomes[0] == "Alto-falantes internos" && l.nomes[1] == "Fone");
  assert(l.ids[0] == 40 && l.ids[1] == 42);
  assert(l.atual == 0);

  // sem padrão marcado: nada selecionado
  alto.isDefault = false;
  assert(SomAparelhos::montar({alto, fone}).atual == ListaAparelhos::kNenhum);
  assert(SomAparelhos::montar({}).nomes.empty());

  assert(SomAparelhos::paraPorcento(0.6F) == 60);
  assert(SomAparelhos::paraPorcento(1.7F) == 100); // volume acima de 100% do mixer não estoura a barra
  assert(SomAparelhos::paraPorcento(-1.0F) == 0);
  assert(SomAparelhos::dePorcento(50.0) == 0.5F);
  assert(SomAparelhos::dePorcento(250.0) == 1.0F);
  return 0;
}
