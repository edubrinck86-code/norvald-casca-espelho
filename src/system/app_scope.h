#pragma once

#include <string>

namespace app_scope {

  // 24/12/2026: põe um app recém-aberto num grupo próprio do systemd do usuário. Sem isso ele nasce no grupo da
  // sessão, junto do Wayfire e da casca, e disputa a memória reservada para a tela. Bloqueia: chamar fora do fio da tela.
  void mover(int pid, const std::string& app);

  // só letras, números, ponto e traço: o systemd recusa o resto
  [[nodiscard]] std::string nomeDoGrupo(const std::string& app, int pid);

} // namespace app_scope
