#pragma once

// As mudanças feitas na cópia em memória antes de o Google responder (e a única coisa que o modo demonstração faz).

#include "shell/norvald/tarefas_modelo.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace norvald::tarefas {

  [[nodiscard]] Tarefa* achar(std::vector<Tarefa>& todas, std::string_view id);
  // tira a tarefa e as subtarefas dela; a primeira do retorno é a própria
  [[nodiscard]] std::vector<Tarefa> retirar(std::vector<Tarefa>& todas, std::string_view id);
  // põe de volta o que retirar() devolveu
  void devolver(std::vector<Tarefa>& todas, std::vector<Tarefa> retiradas);
  // nova no topo da lista (ou das subtarefas), como o Google faz
  void inserirNoTopo(std::vector<Tarefa>& todas, Tarefa nova);
  void trocarDeLista(std::vector<Tarefa>& todas, std::string_view id, const ListaDeTarefas& destino);
  // Sobe (-1) ou desce (+1) entre as irmãs abertas. Devolve o id que passa a vir antes ("" = primeira);
  // nullopt se não há para onde ir.
  [[nodiscard]] std::optional<std::string> reordenar(std::vector<Tarefa>& todas, std::string_view id, int passo);

} // namespace norvald::tarefas
