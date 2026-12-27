#pragma once

#include "notification/notification_manager.h"

#include <cstdint>
#include <map>
#include <memory>
#include <string>

class SessionBus;
namespace sdbus {
  class IProxy;
}

namespace norvald::apps {

  // Um aviso pedido a quem mostra os avisos da sessão (org.freedesktop.Notifications), com os botões voltando para cá.
  class AvisosSistema {
  public:
    explicit AvisosSistema(SessionBus& barramento);
    ~AvisosSistema();
    AvisosSistema(const AvisosSistema&) = delete;
    AvisosSistema& operator=(const AvisosSistema&) = delete;

    // 0 = ninguém mostrou
    std::uint32_t mostrar(const NotificationRequest& pedido);
    void fechar(std::uint32_t id);

  private:
    std::unique_ptr<sdbus::IProxy> m_servico;
    std::map<std::uint32_t, InternalNotificationActionHandler> m_acoes;
    std::map<std::uint32_t, std::string> m_passes; // xdg-activation, chega antes do botão
  };

} // namespace norvald::apps
