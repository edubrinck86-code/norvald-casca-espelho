#pragma once

// Norvald OS: os tipos do app Agenda. Instantes em UTC; o dia e a hora de parede saem do fuso (agenda_tempo).

#include <chrono>
#include <string>
#include <vector>

namespace norvald::agenda {

  using Dia = std::chrono::local_days;
  using Instante = std::chrono::sys_seconds;

  struct Convidado {
    std::string nome;
    std::string resposta; // accepted | declined | tentative | needsAction
    std::string email;
  };

  struct Agenda {
    std::string id;
    std::string nome;
    std::string cor; // "#rrggbb"
    bool editavel = false;
  };

  struct Evento {
    std::string id;
    std::string agendaId;
    std::string agendaNome;
    std::string cor;
    std::string titulo;
    std::string local;
    std::string descricao;
    std::string reuniao; // link do Meet ou do local
    std::string serieId; // vazio = não se repete
    Instante inicio{};
    Instante fim{}; // exclusivo; dia inteiro: meia-noite local do dia seguinte ao último
    bool diaInteiro = false;
    bool editavel = false;
    std::vector<Convidado> convidados;
    // Contrato v1 do motor: link norvald:// inteiro, como veio. Fica só nesta máquina, preso ao id (nunca vai ao Google).
    std::string origem;
  };

  // O que a pessoa escreve: criar ou o "depois" de uma edição.
  struct Rascunho {
    std::string agendaId;
    std::string titulo;
    std::string local;
    std::string descricao;
    Instante inicio{};
    Instante fim{};
    bool diaInteiro = false;
    std::string origem; // só local
  };

  // Em evento repetido: só esta vez ou a série toda.
  enum class Alcance { SoEste, Todos };

  [[nodiscard]] inline Rascunho rascunhoDe(const Evento& e) {
    return {e.agendaId, e.titulo, e.local, e.descricao, e.inicio, e.fim, e.diaInteiro, e.origem};
  }

} // namespace norvald::agenda
