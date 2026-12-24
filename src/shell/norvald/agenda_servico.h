#pragma once

// Norvald OS: o que a tela pede à Agenda: eventos de um período (sem as agendas escondidas) e apagar com
// 5 segundos para desfazer. Nada é mandado antes do prazo.

#include "core/timer_manager.h"
#include "shell/norvald/agenda_fonte.h"
#include "shell/norvald/agenda_origens.h"
#include "shell/norvald/agenda_tempo.h"

#include <memory>
#include <optional>
#include <set>

namespace norvald::agenda {

  class Servico {
  public:
    static constexpr std::chrono::seconds kPrazoDeDesfazer{5};

    Servico(std::unique_ptr<Fonte> fonte, Fuso fuso);

    [[nodiscard]] Fonte& fonte() noexcept { return *m_fonte; }
    [[nodiscard]] const Fonte& fonte() const noexcept { return *m_fonte; }
    [[nodiscard]] Fuso fuso() const noexcept { return m_fuso; }
    [[nodiscard]] Origens& origens() noexcept { return m_origens; }
    // cria na fonte e prende o link de origem ao id que voltar (o link não vai junto)
    void criar(const Rascunho& r);

    // Eventos que tocam algum dia de [primeiro, ultimo], em ordem de início (dia inteiro antes).
    [[nodiscard]] std::vector<Evento> entre(Dia primeiro, Dia ultimo) const;

    void esconder(const std::string& agendaId, bool escondida);
    [[nodiscard]] bool escondida(const std::string& agendaId) const { return m_escondidas.contains(agendaId); }
    [[nodiscard]] const std::set<std::string>& escondidas() const noexcept { return m_escondidas; }
    void escondidasIniciais(std::set<std::string> ids) { m_escondidas = std::move(ids); }

    // Some da tela já; vai à fonte depois do prazo. Um segundo pedido manda o primeiro na hora.
    void apagar(const Evento& e, Alcance alcance);
    bool desfazer();
    void confirmarApagar(); // o prazo venceu
    [[nodiscard]] bool apagando() const noexcept { return m_pendente.has_value(); }

    void aoMudar(std::function<void()> cb) { m_aoMudar = std::move(cb); }

  private:
    struct Pendente {
      Evento evento;
      Alcance alcance = Alcance::SoEste;
    };
    void avisar() {
      if (m_aoMudar) {
        m_aoMudar();
      }
    }

    std::unique_ptr<Fonte> m_fonte;
    Fuso m_fuso;
    Origens m_origens;
    std::set<std::string> m_escondidas;
    std::optional<Pendente> m_pendente;
    Timer m_prazo;
    std::function<void()> m_aoMudar;
  };

} // namespace norvald::agenda
