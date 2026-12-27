#pragma once

// Norvald OS (20/12/2026): a lista de redes da Central sem o corte em 8 de listas_conexao (achado B-central-hardware:
// "corta em 8 redes sem aviso"). Mesma regra de ordem (ativa, salvas, sinal); quem mostra decide quantas linhas.

#include "dbus/network/network_types.h"

#include <functional>
#include <string>
#include <vector>

namespace norvald {

  // uma rede por nome (o ponto mais forte), a ativa e as salvas primeiro, depois por sinal
  std::vector<AccessPointInfo> redeListaCompleta(
      const std::vector<AccessPointInfo>& pontos, const std::function<bool(const std::string&)>& salva
  );

} // namespace norvald
