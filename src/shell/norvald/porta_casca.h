#pragma once

// Norvald OS (24/12/2026): o que Tarefas e Agenda respondem a quem está fora da casca (noctalia msg porta '<json>').
// Lê, cria e muda. Excluir não existe aqui: é clique do dono, na janela.

#include "shell/norvald/agenda_servico.h"
#include "shell/norvald/google_tarefas_api.h"
#include "shell/norvald/tarefas_modelo.h"

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace norvald::porta {

  // O que a porta precisa das Tarefas; assim o teste não precisa de rede nem de conta.
  struct FonteDeTarefas {
    bool pronta = false;
    std::string falha; // a última escrita que o Google não aceitou
    std::vector<Tarefa> tarefas;
    std::vector<ListaDeTarefas> listas;
    std::function<void(const std::string& lista, const std::string& titulo, const std::string& notas,
                       const std::string& vence)>
        criar;
    std::function<void(const std::string& lista, const std::string& id, bool feita)> concluir;
    std::function<void(const std::string& lista, const std::string& id, const tarefas::api::Edicao&)> editar;
  };

  // Uma linha de JSON: {"certo":true,...} ou {"certo":false,"erro":"frase para mostrar"}.
  [[nodiscard]] std::string atender(std::string_view pedido, agenda::Servico* agenda, const FonteDeTarefas& tarefas,
                                    agenda::Dia hoje);

} // namespace norvald::porta
