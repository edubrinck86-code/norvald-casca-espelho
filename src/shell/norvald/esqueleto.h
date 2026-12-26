#pragma once

// Norvald OS (22/12/2026): o esqueleto do que ainda está carregando. Pedido dele: "os botões, skeleton, e etc.".
// No lugar de "Lendo…", linhas no formato do que vai chegar (bolinha + título + linha curta), em papel a 7%/5%:
// a tela não pula quando os dados chegam. Sem animação (movimento só quando responde a um gesto).

#include <memory>

class Node;

namespace norvald {

  // `n` linhas de lista (tarefa, compromisso) na largura disponível
  [[nodiscard]] std::unique_ptr<Node> esqueletoLista(int n, float escala);

} // namespace norvald
