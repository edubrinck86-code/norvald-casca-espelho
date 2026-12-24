#pragma once

// Norvald OS (18/12/2026): Configurações › Som. Monta a lista de aparelhos que o usuário pode escolher (saída ou entrada)
// e converte volume de 0 a 1 do PipeWire em porcentagem da barra. Fica fora da tela para dar para testar sem janela.

#include "pipewire/pipewire_service.h"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

namespace norvald {

  struct ListaAparelhos {
    static constexpr std::size_t kNenhum = std::numeric_limits<std::size_t>::max();
    std::vector<std::string> nomes;
    std::vector<std::uint32_t> ids;
    std::size_t atual = kNenhum; // posição do aparelho padrão; kNenhum se nenhum está marcado
  };

  class SomAparelhos {
  public:
    // só aparelhos de verdade e disponíveis (HDMI desligado e fluxos de programas ficam de fora)
    static ListaAparelhos montar(const std::vector<AudioNode>& nos);
    static int paraPorcento(float volume);
    static float dePorcento(double porcento);
  };

} // namespace norvald
