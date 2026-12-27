#pragma once

#include "apps/app_proprio.h"
#include "apps/espera_porta.h"
#include "shell/norvald/goa_token.h"
#include "shell/norvald/google_tarefas.h"
#include "shell/norvald/tarefas_janela.h"

#include <chrono>

namespace norvald::apps {

  struct FichaApp;
  struct NucleoApp;

  class AppTarefas final : public AppProprio {
  public:
    AppTarefas(NucleoApp& nucleo, const FichaApp& ficha);

    void ligarTela(TelaApp& tela) override;
    void abrir(const std::string& pedido) override;
    [[nodiscard]] bool aberta() const override { return m_janela.aberta(); }
    [[nodiscard]] wl_surface* superficie() const override { return m_janela.superficie(); }
    bool ponteiro(const PointerEvent& evento) override { return m_janela.onPointerEvent(evento); }
    void tecla(const KeyboardEvent& evento) override { m_janela.onKeyboardEvent(evento); }
    void repintar() override { m_janela.repintar(); }
    void refazer() override { m_janela.refazer(); }
    [[nodiscard]] bool ocupado() const override { return m_tarefas.escrevendo(); }
    void porta(const std::string& pedido, Responder responder) override;

  private:
    [[nodiscard]] std::string atender(const std::string& pedido);

    NucleoApp& m_nucleo;
    GoaToken m_acesso;
    GoogleTarefas m_tarefas;
    NorvaldTarefasJanela m_janela;
    EsperaPorta m_espera;
    std::chrono::steady_clock::time_point m_pediuLeitura{};
  };

} // namespace norvald::apps
