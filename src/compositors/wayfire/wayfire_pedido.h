#pragma once

#include <nlohmann/json_fwd.hpp>
#include <optional>

namespace compositors::wayfire {

  // Um pedido solto ao IPC do Wayfire ($WAYFIRE_SOCKET), em conexão própria: ação rara do dono (encaixar uma janela)
  // não divide a conexão dos espaços. nullopt = sem Wayfire, sem resposta no prazo ou resposta ilegível.
  [[nodiscard]] std::optional<nlohmann::json> pedir(const nlohmann::json& mensagem);

} // namespace compositors::wayfire
