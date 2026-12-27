#include "apps/avisos_sistema.h"

#include "core/log.h"
#include "dbus/session_bus.h"

#include <chrono>
#include <sdbus-c++/sdbus-c++.h>
#include <string>
#include <vector>

namespace norvald::apps {

  namespace {
    constexpr Logger kLog("avisos");
    constexpr auto kInterface = "org.freedesktop.Notifications";
    constexpr auto kPrazo = std::chrono::seconds(3);
  } // namespace

  AvisosSistema::AvisosSistema(SessionBus& barramento)
      : m_servico(sdbus::createProxy(
            barramento.connection(), sdbus::ServiceName{kInterface}, sdbus::ObjectPath{"/org/freedesktop/Notifications"}
        )) {
    m_servico->uponSignal("ActivationToken").onInterface(kInterface).call([this](std::uint32_t id, std::string passe) {
      if (m_acoes.contains(id)) {
        m_passes[id] = std::move(passe);
      }
    });
    m_servico->uponSignal("ActionInvoked").onInterface(kInterface).call([this](std::uint32_t id, std::string acao) {
      const auto i = m_acoes.find(id);
      if (i == m_acoes.end()) {
        return; // aviso de outro programa
      }
      const auto feito = i->second; // o gancho pode mostrar outro aviso e mexer no mapa
      const auto passe = m_passes[id];
      m_acoes.erase(i);
      m_passes.erase(id);
      if (feito) {
        feito(acao, passe);
      }
    });
    m_servico->uponSignal("NotificationClosed").onInterface(kInterface).call([this](std::uint32_t id, std::uint32_t) {
      m_acoes.erase(id);
      m_passes.erase(id);
    });
  }

  AvisosSistema::~AvisosSistema() = default;

  std::uint32_t AvisosSistema::mostrar(const NotificationRequest& p) {
    std::map<std::string, sdbus::Variant> dicas{
        {"desktop-entry", sdbus::Variant{std::string("norvald-cofre")}},
        // o pedido de chave espera a decisão: não some sozinho nem passa calado
        {"urgency", sdbus::Variant{static_cast<std::uint8_t>(p.timeout == 0 ? 2 : 1)}},
    };
    std::uint32_t id = 0;
    try {
      m_servico->callMethod("Notify")
          .onInterface(kInterface)
          .withTimeout(kPrazo)
          .withArguments(p.appName, std::uint32_t{0}, std::string("norvald-cofre"), p.summary, p.body, p.actions, dicas,
                         p.timeout)
          .storeResultsTo(id);
    } catch (const sdbus::Error& e) {
      kLog.warn("sem quem mostre avisos: {}", e.what());
      return 0;
    }
    if (p.actionHandler) {
      m_acoes[id] = p.actionHandler;
    }
    return id;
  }

  void AvisosSistema::fechar(std::uint32_t id) {
    m_acoes.erase(id);
    m_passes.erase(id);
    if (id == 0) {
      return;
    }
    try {
      m_servico->callMethod("CloseNotification").onInterface(kInterface).withTimeout(kPrazo).withArguments(id);
    } catch (const sdbus::Error& e) {
      kLog.debug("o aviso já tinha saído: {}", e.what());
    }
  }

} // namespace norvald::apps
