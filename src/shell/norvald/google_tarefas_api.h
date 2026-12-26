#pragma once

// A conversa com a API do Google Tasks sem rede: endereços, corpos dos pedidos e leitura das respostas.

#include "shell/norvald/tarefas_modelo.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace norvald::tarefas::api {

  inline constexpr std::string_view kBase = "https://tasks.googleapis.com/tasks/v1";

  // só o que vier preenchido muda; vence "" tira a data
  struct Edicao {
    std::optional<std::string> titulo;
    std::optional<std::string> notas;
    std::optional<std::string> vence;
  };

  template <typename T> struct Pagina {
    std::vector<T> itens;
    std::string proxima; // nextPageToken
  };

  // nullopt = resposta ilegível
  [[nodiscard]] std::optional<Pagina<ListaDeTarefas>> lerListas(std::string_view corpo);
  [[nodiscard]] std::optional<Pagina<Tarefa>> lerTarefas(std::string_view corpo, const ListaDeTarefas& lista);

  // o id da tarefa que o Google devolveu depois de criar ou mover; "" se não deu para ler
  [[nodiscard]] std::string lerId(std::string_view corpo);

  [[nodiscard]] std::string urlDasListas();
  [[nodiscard]] std::string urlDaLista(std::string_view listaId); // …/lists/{id}/tasks
  [[nodiscard]] std::string urlDaTarefa(std::string_view listaId, std::string_view id);
  // destino, pai e anterior vazios ficam de fora (sem anterior = primeira posição)
  [[nodiscard]] std::string urlDeMover(std::string_view listaId, std::string_view id, std::string_view destino,
                                       std::string_view pai, std::string_view anterior);

  [[nodiscard]] std::string corpoDeCriar(std::string_view titulo, std::string_view notas, std::string_view vence);
  [[nodiscard]] std::string corpoDeEditar(const Edicao& edicao);
  [[nodiscard]] std::string corpoDeConcluir(bool feita);
  [[nodiscard]] std::string corpoDeLista(std::string_view nome);

} // namespace norvald::tarefas::api
