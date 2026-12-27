#include "apps/app_agenda.h"

#include "apps/nucleo_app.h"
#include "apps/tela_app.h"
#include "shell/norvald/contas_abrir.h"
#include "shell/norvald/porta_casca.h"
#include "system/process.h"

namespace norvald::apps {

  AppAgenda::AppAgenda(NucleoApp& nucleo)
      : m_nucleo(nucleo), m_acesso(nucleo.barramento),
        m_agenda(nucleo.config, nucleo.http, nucleo.segredos, nucleo.chaveDoDisco) {
    m_agenda.setGoaTokenProvider([this](std::function<void(bool, std::string)> cb) { m_acesso.pedir(std::move(cb)); });
    m_nucleo.chaveDoDisco.setChangeCallback([this] { m_agenda.syncCachePersistence(); });
    const auto& guarda = m_nucleo.config.config().storage;
    // true: a chave do disco é a da casca. Este app usa a que existe e nunca cria outra por cima
    m_nucleo.chaveDoDisco.configure(guarda.keySource, guarda.keyFile, true);
    m_nucleo.segredos.retryAvailabilityCheck();
    m_agenda.initialize();
    m_janela.ligarServico(&m_nucleo.config, &m_nucleo.http, &m_agenda, &m_acesso);
    m_janela.aoMudar([this] {
      if (m_janela.servico()->fonte().estado() != agenda::Fonte::Estado::Carregando) {
        m_espera.soltar();
      }
    });
    abrirContas() = [] { (void)process::launchDetachedTracked({"norvald-cofre", "contas"}); };
  }

  AppAgenda::~AppAgenda() {
    m_janela.aoMudar({});
    abrirContas() = {};
    m_nucleo.chaveDoDisco.setChangeCallback({});
  }

  void AppAgenda::ligarTela(TelaApp& tela) { m_janela.ligarTela(tela.wayland, &tela.render); }

  void AppAgenda::porta(const std::string& pedido, Responder responder) {
    if (m_janela.servico()->fonte().estado() != agenda::Fonte::Estado::Carregando) {
      responder(atender(pedido));
      return;
    }
    m_espera.juntar([this, pedido, responder = std::move(responder)] { responder(atender(pedido)); });
  }

  std::string AppAgenda::atender(const std::string& pedido) const {
    const auto agora = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    return porta::atender(pedido, m_janela.servico(), {}, agenda::paraLocal(agenda::fusoLocal(), agora).dia);
  }

} // namespace norvald::apps
