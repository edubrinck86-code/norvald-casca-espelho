#pragma once

#include "dbus/system_bus.h"
#include "dbus/system_bus_poll_source.h"

#include <functional>
#include <memory>

namespace sdbus {
  class IProxy;
}

namespace norvald::apps {

  // Avisa quando a sessão é bloqueada, por qualquer tela de bloqueio: quem conta é o logind.
  class VigiaBloqueio {
  public:
    explicit VigiaBloqueio(std::function<void()> bloqueou);
    ~VigiaBloqueio();
    VigiaBloqueio(const VigiaBloqueio&) = delete;
    VigiaBloqueio& operator=(const VigiaBloqueio&) = delete;

    [[nodiscard]] PollSource* fonte() { return &m_fonte; }

  private:
    std::function<void()> m_bloqueou;
    SystemBus m_barramento;
    SystemBusPollSource m_fonte{m_barramento};
    std::unique_ptr<sdbus::IProxy> m_sessao;
  };

} // namespace norvald::apps
