#pragma once

#include "apps/app_proprio.h"
#include "apps/canal_app.h"
#include "apps/ficha_app.h"
#include "apps/fontes_laco.h"
#include "apps/nucleo_app.h"
#include "apps/tela_app.h"
#include "app/deferred_call_poll_source.h"
#include "app/timer_poll_source.h"
#include "core/timer_manager.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace norvald::apps {

  // O programa de um app separado da casca: uma cópia só, tela ligada quando a janela abre, e fim quando ela fecha.
  class ProgramaApp {
  public:
    using PedirJanela = std::function<void(const std::string& pedido, const std::string& passe)>;
    using CriarApp = std::function<std::unique_ptr<AppProprio>(NucleoApp&, bool residente, const PedirJanela&)>;

    ProgramaApp(FichaApp ficha, const CriarApp& criar, bool residente);
    ~ProgramaApp();
    ProgramaApp(const ProgramaApp&) = delete;
    ProgramaApp& operator=(const ProgramaApp&) = delete;

    // `abrir`: já com a janela; senão espera um pedido e sai se ele não vier
    int rodar(bool abrir, const CanalApp::Opcoes& opcoes);

    // a entrada de todos: --fundo (sem janela), --porta '<json>' (pergunta e imprime a resposta), ou o que abrir
    static int principal(int argc, char** argv, const FichaApp& ficha, const CriarApp& criar);

  private:
    void abrirJanela(const CanalApp::Opcoes& opcoes);
    [[nodiscard]] bool ligarTela(const CanalApp::Opcoes& opcoes);
    void contarFolga();
    [[nodiscard]] std::vector<PollSource*> fontes();
    void laco();

    FichaApp m_ficha;
    bool m_residente = false;
    NucleoApp m_nucleo;
    std::unique_ptr<TelaApp> m_tela;
    std::unique_ptr<AppProprio> m_app; // morre antes da tela e do núcleo
    std::unique_ptr<CanalApp> m_canal;
    DeferredCallPollSource m_adiados;
    TimerPollSource m_relogios;
    FontesDoLaco m_fontes;
    Timer m_folga;
    bool m_tinhaJanela = false;
    bool m_sair = false;
  };

} // namespace norvald::apps
