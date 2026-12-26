#pragma once

// 26/12/2026: o que a prateleira faz com um arquivo. Cada destino faz o serviço ou diz por que não fez.

#include "shell/norvald/prateleira_arrasto.h"

#include <functional>
#include <filesystem>
#include <string>
#include <vector>

class CompositorPlatform;

namespace norvald {

  // a casca liga ao Arquivos: abre a escolha de pasta e responde com ela; vazia = desistiu
  std::function<void(std::function<void(const std::filesystem::path&)>)>& escolherPasta();

  class PrateleiraAcoes {
  public:
    // leva o arquivo da pasta de entrada para outra; o que veio arrastado de outro lugar é só copiado
    enum class Guardar : std::uint8_t { Mover, Copiar };

    // o fim do que demora (PDF, escolha de pasta) chega por aqui, já na linha da casca
    using Avisar = std::function<void(const std::string&)>;

    static PrateleiraArrasto::Resultado fazer(DestinoArrasto d, const std::vector<std::string>& caminhos, Guardar modo,
                                              CompositorPlatform* plataforma, Avisar avisar);

    // sem sobrescrever; a frase diz o que aconteceu com todos
    static std::string levar(const std::vector<std::string>& caminhos, const std::filesystem::path& pasta, Guardar modo);
  };

} // namespace norvald
