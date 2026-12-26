#pragma once

// Norvald OS: a tarefa como o Google Tasks a entrega. Sem lógica: o serviço, a janela e os testes usam a mesma.

#include <string>

namespace norvald {

  struct Tarefa {
    std::string listaId;
    std::string lista;
    std::string id;
    std::string titulo;
    std::string notas;
    std::string vence; // "AAAA-MM-DD" ou vazio
    bool feita = false;
    std::string posicao;     // ordem do Google dentro da lista (texto comparável)
    std::string pai;         // id da tarefa de cima, se é subtarefa
    std::string concluidaEm; // RFC 3339 em UTC
    std::string origem;      // link norvald:// inteiro, como veio; só neste computador (tarefas_origens.h)
  };

  struct ListaDeTarefas {
    std::string id;
    std::string nome;
  };

} // namespace norvald
