#pragma once

// Norvald: o que a ilha sabe dos nossos apps. Aqui só se lê a resposta deles (JSON) e se separa por dia, sem tela e sem
// processo, para poder testar. A Agenda vira conta do calendário do Noctalia; Tarefas e E-mail aparecem na página.

#include "calendar/calendar_types.h"

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace norvald::ilha {

  // nullopt: o app não respondeu direito; lista vazia é resposta boa
  std::optional<std::vector<CalendarEvent>> lerAgenda(std::string_view json);
  std::string pedidoDaAgenda(std::chrono::system_clock::time_point agora); // três meses atrás, um ano adiante

  struct Tarefa {
    std::string id;
    std::string titulo;
    std::string dia; // "AAAA-MM-DD"; vazio se não tem data
    std::string lista;
    bool feita = false;
    bool agora = false; // marcada com a ilha aberta: fica no lugar, senão o segundo clique cai na vizinha (02/01/2027)
  };
  struct Tarefas {
    bool certo = false;
    std::string erro; // o que o app disse quando não deu
    std::vector<Tarefa> todas;
  };
  Tarefas lerTarefas(std::string_view json);
  std::string lerResposta(std::string_view json); // vazio se deu certo; senão, o que o app disse
  std::string pedidoDeConcluir(const std::string& id, bool feita);

  enum class Quando : std::uint8_t { Atrasada, Hoje, Semana, Depois, SemData, Feita };
  Quando quando(const Tarefa& t, std::string_view hoje);
  std::string_view nomeDe(Quando q);
  std::string diaDito(std::string_view dia, std::string_view hoje); // "hoje", "amanhã", "sexta", "15/01", "15/01/2028"
  std::string resumoDasTarefas(const std::vector<Tarefa>& todas, std::string_view hoje);
  std::string hojeIso();

  struct Carta {
    std::string chave;
    std::string de;
    std::string assunto;
    std::int64_t data = 0;
  };
  struct Correio {
    bool certo = false;
    int naoLidas = 0;
    std::int64_t quando = 0;
    std::vector<Carta> ultimas;
  };
  Correio lerCorreio(std::string_view json);

} // namespace norvald::ilha
