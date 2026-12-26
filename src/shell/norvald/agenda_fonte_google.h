#pragma once

// Norvald OS: a Agenda de verdade. Lê o que o CalendarService já sincroniza (contas on-line, CalDAV, ics) e
// escreve no Google. Entre a escrita e a próxima sincronia, a mudança fica sobreposta à leitura.

#include "shell/norvald/agenda_fonte.h"
#include "shell/norvald/google_agenda_escrita.h"

#include <chrono>
#include <cstdint>
#include <memory>

class CalendarService;
class HttpClient;

namespace norvald {
  class GoaToken;
}

namespace norvald::agenda {

  class FonteGoogle : public Fonte {
  public:
    FonteGoogle(CalendarService* calendario, HttpClient& http, GoaToken* token, Fuso fuso);
    ~FonteGoogle() override;

    [[nodiscard]] Estado estado() const override;
    [[nodiscard]] std::vector<Agenda> agendas() const override;
    [[nodiscard]] std::vector<Evento> eventos() const override;
    void criar(const Rascunho& r, Criado aoCriar) override;
    void alterar(const Evento& antes, const Rascunho& depois, Alcance alcance) override;
    void apagar(const Evento& e, Alcance alcance) override;
    void atualizar() override;

  private:
    // mudança já na tela, esperando a leitura confirmar
    struct Sobreposta {
      std::uint64_t ticket = 0;
      std::string id;                  // evento afetado (vazio enquanto o criado não tem id)
      std::string serie;               // apagar "todos": some a série
      std::optional<Evento> evento;    // sem valor = apagado
      std::chrono::steady_clock::time_point ate{};
    };
    [[nodiscard]] std::vector<Evento> lidos() const;
    std::uint64_t sobrepor(Sobreposta s);
    void terminar(std::uint64_t ticket, const std::string& erro, const std::string& id);
    void conferir(); // tira o que a leitura já mostra
    [[nodiscard]] Evento montar(const Rascunho& r, const Evento* base) const;

    CalendarService* m_calendario = nullptr;
    std::unique_ptr<GoogleAgendaEscrita> m_escrita;
    std::vector<Sobreposta> m_sobrepostas;
    std::uint64_t m_ticket = 0;
    std::uint64_t m_inscricao = 0;
    std::shared_ptr<bool> m_vivo = std::make_shared<bool>(true);
  };

} // namespace norvald::agenda
