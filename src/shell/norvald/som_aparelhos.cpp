#include "shell/norvald/som_aparelhos.h"

#include <algorithm>
#include <cmath>

namespace norvald {

  ListaAparelhos SomAparelhos::montar(const std::vector<AudioNode>& nos) {
    ListaAparelhos lista;
    for (const auto& n : nos) {
      // "Stream" são os programas tocando, não aparelhos (mesmo filtro que a página Dispositivo já usava)
      if (!n.available || n.mediaClass.find("Stream") != std::string::npos) {
        continue;
      }
      if (n.isDefault && lista.atual == ListaAparelhos::kNenhum) {
        lista.atual = lista.ids.size();
      }
      lista.nomes.push_back(audioDeviceLabel(n));
      lista.ids.push_back(n.id);
    }
    return lista;
  }

  int SomAparelhos::paraPorcento(float volume) {
    return static_cast<int>(std::lround(std::clamp(volume, 0.0F, 1.0F) * 100.0F));
  }

  float SomAparelhos::dePorcento(double porcento) {
    return static_cast<float>(std::clamp(porcento, 0.0, 100.0) / 100.0);
  }

} // namespace norvald
