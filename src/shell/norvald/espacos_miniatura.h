#pragma once

// 20/12/2026 (F6): o que cada cartão de Espaços mostra no lugar da miniatura. O Wayfire 0.9 só entrega captura de
// tela da saída inteira, ou seja, só do espaço aberto; os outros 15 não têm imagem para pegar. O que a ponte
// (WayfireWorkspaceState) entrega por janela é app, título e posição, sem tamanho. Por isso a miniatura é a fileira
// dos ícones dos apps que estão no espaço, na ordem em que as janelas aparecem, sem repetir app.

#include "compositors/workspace_backend.h"

#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

namespace norvald {

  struct AppDoEspaco {
    std::string appId;
    std::string icone; // nome do ícone que o compositor informou; vazio = usar o appId
  };

  struct MiniaturaDoEspaco {
    std::vector<AppDoEspaco> apps; // até o limite pedido, um por app
    int janelas = 0;               // todas as janelas do espaço, inclusive minimizadas
    int appsAlemDoLimite = 0;      // apps distintos que não couberam em `apps` (o "+N" do cartão)
  };

  // Agrupa as janelas pelo nome do espaço ("1".."16"). Janela sem appId conta em `janelas`, mas não vira ícone.
  std::unordered_map<std::string, MiniaturaDoEspaco>
  miniaturasPorEspaco(const std::vector<WorkspaceWindowAssignment>& janelas, std::size_t maxApps);

  // "vazio", "1 janela", "3 janelas": a linha de baixo do cartão quando o espaço não é o aberto.
  std::string textoJanelas(int janelas);

} // namespace norvald
