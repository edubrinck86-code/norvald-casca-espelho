#pragma once

// O que cada visão mostra e em que ordem. Puro: recebe a lista do serviço e devolve ponteiros para ela.

#include "shell/norvald/tarefas_modelo.h"

#include <string>
#include <string_view>
#include <vector>

namespace norvald::tarefas {

  using Lista = std::vector<const Tarefa*>;

  struct Dia {
    std::string iso;
    Lista tarefas;
  };

  struct Hoje {
    Lista atrasadas; // a mais velha primeiro
    Lista doDia;     // prioridade, depois hora
  };

  [[nodiscard]] Hoje visaoHoje(const std::vector<Tarefa>& todas, std::string_view hoje);
  [[nodiscard]] std::vector<Dia> visaoProximos(const std::vector<Tarefa>& todas, std::string_view de, int dias);
  // as abertas da lista na ordem do Google (a mesma do celular), subtarefa logo abaixo da mãe
  [[nodiscard]] Lista visaoLista(const std::vector<Tarefa>& todas, std::string_view listaId);
  [[nodiscard]] Lista visaoEtiqueta(const std::vector<Tarefa>& todas, std::string_view etiqueta);
  [[nodiscard]] Lista visaoPrioridade(const std::vector<Tarefa>& todas, int prioridade);
  [[nodiscard]] Lista visaoSemData(const std::vector<Tarefa>& todas);
  // título, notas, lista e etiquetas; sem diferenciar acento; abertas primeiro
  [[nodiscard]] Lista visaoBusca(const std::vector<Tarefa>& todas, const std::vector<Tarefa>& antigas,
                                 std::string_view busca);
  // agrupadas pelo dia em que foram concluídas, o mais novo primeiro
  [[nodiscard]] std::vector<Dia> visaoConcluidas(const std::vector<Tarefa>& todas,
                                                 const std::vector<Tarefa>& antigas);
  [[nodiscard]] std::vector<std::string> etiquetasDe(const std::vector<Tarefa>& todas);
  [[nodiscard]] Lista subtarefasDe(const std::vector<Tarefa>& todas, std::string_view paiId);

} // namespace norvald::tarefas
