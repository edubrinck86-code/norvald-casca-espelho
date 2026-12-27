#include "apps/app_cofre.h"

#include "apps/nucleo_app.h"
#include "core/log.h"
#include "shell/norvald/cofre_cliente.h"

#include <exception>
#include <thread>
#include <utility>

namespace norvald::apps {

  namespace {
    constexpr Logger kLog("cofre");
  } // namespace

  AppCofre::AppCofre(NucleoApp& nucleo, bool residente)
      : m_contas(nucleo.barramento), m_janela(nucleo.config, m_contas), m_avisos(nucleo.barramento) {
    if (residente) {
      iniciarPlantao();
    }
  }

  void AppCofre::iniciarPlantao() {
    m_pedidos = std::make_unique<CofrePedidos>(
        CofrePedidos::Avisos{
            .mostrar = [this](NotificationRequest n) {
              if (n.actionHandler) {
                n.actionHandler = [this, feito = std::move(n.actionHandler)](const std::string& acao,
                                                                             const std::string& passe) {
                  m_passe = passe;
                  feito(acao, passe);
                };
              }
              return m_avisos.mostrar(n);
            },
            .fechar = [this](std::uint32_t id) { m_avisos.fechar(id); },
        },
        [this] {
          if (pedirJanela) {
            pedirJanela("", std::exchange(m_passe, {}));
          }
        }
    );
    m_pedidos->comecar();
    try {
      // tela bloqueada, cofre trancado
      m_bloqueio = std::make_unique<VigiaBloqueio>([] {
        std::thread([] { CofreCliente().trancar(); }).detach();
      });
    } catch (const std::exception& e) {
      kLog.error("sem acompanhar o bloqueio da tela: {}", e.what()); // resta o prazo de 5 min do serviço
    }
  }

  std::vector<PollSource*> AppCofre::fontes() {
    if (m_bloqueio != nullptr) {
      return {m_bloqueio->fonte()};
    }
    return {};
  }

} // namespace norvald::apps
