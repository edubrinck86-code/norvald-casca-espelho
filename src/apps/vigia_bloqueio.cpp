#include "apps/vigia_bloqueio.h"

#include "core/log.h"

#include <map>
#include <sdbus-c++/sdbus-c++.h>
#include <string>
#include <vector>

namespace norvald::apps {

  namespace {
    constexpr Logger kLog("bloqueio");
    constexpr auto kSessao = "org.freedesktop.login1.Session";
    const sdbus::ServiceName kLogind{"org.freedesktop.login1"};
  } // namespace

  VigiaBloqueio::VigiaBloqueio(std::function<void()> bloqueou) : m_bloqueou(std::move(bloqueou)) {
    // "auto" é a sessão de quem pergunta; um serviço do systemd não tem sessão, então vale a gráfica do usuário
    auto usuario = sdbus::createProxy(
        m_barramento.connection(), kLogind, sdbus::ObjectPath{"/org/freedesktop/login1/user/self"}
    );
    const sdbus::Variant v = usuario->getProperty("Display").onInterface("org.freedesktop.login1.User");
    const auto tela = v.get<sdbus::Struct<std::string, sdbus::ObjectPath>>();
    m_sessao = sdbus::createProxy(m_barramento.connection(), kLogind, tela.get<1>());
    m_sessao->uponSignal("Lock").onInterface(kSessao).call([this] { m_bloqueou(); });
    m_sessao->uponSignal("PropertiesChanged")
        .onInterface("org.freedesktop.DBus.Properties")
        .call([this](const std::string& de, const std::map<std::string, sdbus::Variant>& mudou,
                     const std::vector<std::string>&) {
          const auto i = mudou.find("LockedHint");
          if (de == kSessao && i != mudou.end() && i->second.get<bool>()) {
            m_bloqueou();
          }
        });
    kLog.info("acompanhando o bloqueio de {}", tela.get<0>());
  }

  VigiaBloqueio::~VigiaBloqueio() = default;

} // namespace norvald::apps
