#pragma once

#include "apps/app_proprio.h"
#include "apps/espera_porta.h"
#include "calendar/calendar_poll_source.h"
#include "calendar/calendar_service.h"
#include "shell/norvald/agenda_janela.h"
#include "shell/norvald/goa_token.h"

namespace norvald::apps {

  struct NucleoApp;

  class AppAgenda final : public AppProprio {
  public:
    explicit AppAgenda(NucleoApp& nucleo);
    ~AppAgenda() override;

    void ligarTela(TelaApp& tela) override;
    void abrir(const std::string& pedido) override { m_janela.abrir(pedido); } // "AAAA-MM-DD"
    [[nodiscard]] bool aberta() const override { return m_janela.aberta(); }
    [[nodiscard]] wl_surface* superficie() const override { return m_janela.superficie(); }
    bool ponteiro(const PointerEvent& evento) override { return m_janela.onPointerEvent(evento); }
    void tecla(const KeyboardEvent& evento) override { m_janela.onKeyboardEvent(evento); }
    void repintar() override { m_janela.repintar(); }
    void refazer() override { m_janela.refazer(); }
    [[nodiscard]] std::vector<PollSource*> fontes() override { return {&m_fonteAgenda}; }
    void porta(const std::string& pedido, Responder responder) override;

  private:
    [[nodiscard]] std::string atender(const std::string& pedido) const;

    NucleoApp& m_nucleo;
    GoaToken m_acesso;
    CalendarService m_agenda;
    CalendarPollSource m_fonteAgenda{m_agenda};
    NorvaldAgendaJanela m_janela;
    EsperaPorta m_espera;
  };

} // namespace norvald::apps
