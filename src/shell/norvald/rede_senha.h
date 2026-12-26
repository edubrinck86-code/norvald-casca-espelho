#pragma once

// Norvald OS (20/12/2026): validação da senha de Wi-Fi antes de mandar ao NetworkManager. Sem isto, uma senha curta
// demais vira "conexão falhou" uns 10 s depois, e o Eduardo não saberia se errou a senha ou se a rede recusou.

#include "dbus/network/network_manager_security.h"

#include <string>

namespace norvald {

  // vazio = senha aceitável; senão, o texto (pt-BR) para mostrar embaixo do campo
  std::string redeSenhaProblema(network_manager_security::KeyManagement tipo, const std::string& senha);

} // namespace norvald
