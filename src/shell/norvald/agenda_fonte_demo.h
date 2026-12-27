#pragma once

// Norvald OS: agenda inventada, só na memória, para NORVALD_DEMO=1. Nunca chama a rede.

#include "shell/norvald/agenda_fonte.h"
#include "shell/norvald/agenda_tempo.h"

namespace norvald::agenda {

  class FonteDemo : public Fonte {
  public:
    FonteDemo(Fuso fuso, Dia hoje);

    [[nodiscard]] Estado estado() const override { return Estado::Pronto; }
    [[nodiscard]] std::vector<Agenda> agendas() const override { return m_agendas; }
    [[nodiscard]] std::vector<Evento> eventos() const override { return m_eventos; }
    void criar(const Rascunho& r, Criado aoCriar) override;
    void alterar(const Evento& antes, const Rascunho& depois, Alcance alcance) override;
    void apagar(const Evento& e, Alcance alcance) override;
    void atualizar() override { avisar(); }

  private:
    void vestir(Evento& e) const; // nome e cor da agenda

    Fuso m_fuso;
    std::vector<Agenda> m_agendas;
    std::vector<Evento> m_eventos;
    int m_proximo = 0;
  };

} // namespace norvald::agenda
