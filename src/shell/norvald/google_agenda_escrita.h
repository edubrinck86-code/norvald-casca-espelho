#pragma once

// Norvald OS: a escrita na Agenda do Google (API v3) com o token das Contas on-line, como o google_tarefas faz
// com o Tasks. Criar, alterar, mover de agenda e apagar; "todos" de uma série mexe no evento mestre.
// Nunca convida ninguém (sendUpdates=none e nenhum campo de convidados).

#include "shell/norvald/agenda_tempo.h"

#include <functional>
#include <string>

class HttpClient;

namespace norvald {
  class GoaToken;
}

namespace norvald::agenda {

  class GoogleAgendaEscrita {
  public:
    // erro vazio = deu certo; id = o do evento criado
    using Fim = std::function<void(const std::string& erro, const std::string& id)>;

    GoogleAgendaEscrita(HttpClient& http, GoaToken& token, Fuso fuso);

    void criar(const Rascunho& r, Fim fim);
    void alterar(const Evento& antes, const Rascunho& depois, Alcance alcance, Fim fim);
    void apagar(const Evento& e, Alcance alcance, Fim fim);

  private:
    using Resposta = std::function<void(long status, const std::string& corpo)>;
    void chamar(std::string metodo, std::string url, std::string corpo, Resposta cb, bool repetir = true);
    void patch(const std::string& agendaId, const std::string& id, const std::string& corpo, Fim fim);
    static std::string erroDe(long status);

    HttpClient& m_http;
    GoaToken& m_token;
    Fuso m_fuso;
  };

} // namespace norvald::agenda
