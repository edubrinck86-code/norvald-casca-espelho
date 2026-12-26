#include "shell/norvald/goa_token.h"

#include "core/log.h"
#include "dbus/session_bus.h"

#include <map>
#include <optional>
#include <sdbus-c++/sdbus-c++.h>
#include <utility>

namespace norvald {
  namespace {

    constexpr Logger kLog("goa");

    const sdbus::ServiceName kGoa{"org.gnome.OnlineAccounts"};
    const sdbus::ObjectPath kRaiz{"/org/gnome/OnlineAccounts"};
    constexpr auto kObjectManager = "org.freedesktop.DBus.ObjectManager";
    constexpr auto kConta = "org.gnome.OnlineAccounts.Account";
    constexpr auto kOAuth2 = "org.gnome.OnlineAccounts.OAuth2Based";

    using Propriedades = std::map<std::string, sdbus::Variant>;
    using Interfaces = std::map<std::string, Propriedades>;
    using Objetos = std::map<sdbus::ObjectPath, Interfaces>;

    bool ehGoogle(const Interfaces& ifaces) {
      const auto conta = ifaces.find(kConta);
      if (conta == ifaces.end() || !ifaces.contains(kOAuth2)) {
        return false;
      }
      const auto tipo = conta->second.find("ProviderType");
      if (tipo == conta->second.end()) {
        return false;
      }
      try {
        return tipo->second.get<std::string>() == "google";
      } catch (const sdbus::Error&) {
        return false;
      }
    }

  } // namespace

  GoaToken::GoaToken(SessionBus& bus) : m_bus(bus) {}

  GoaToken::~GoaToken() = default;

  void GoaToken::esquecer() noexcept {
    m_token.clear();
    m_validade = {};
  }

  void GoaToken::pedir(Resposta cb) {
    if (!m_token.empty() && std::chrono::steady_clock::now() + std::chrono::minutes(1) < m_validade) {
      cb(true, m_token);
      return;
    }
    if (m_conta != nullptr) {
      pedirToken(std::move(cb));
    } else {
      acharConta(std::move(cb));
    }
  }

  void GoaToken::acharConta(Resposta cb) {
    try {
      if (m_raiz == nullptr) {
        m_raiz = sdbus::createProxy(m_bus.connection(), kGoa, kRaiz);
      }
      m_raiz->callMethodAsync("GetManagedObjects")
          .onInterface(kObjectManager)
          .uponReplyInvoke([this, cb = std::move(cb)](std::optional<sdbus::Error> erro, const Objetos& objetos) {
            if (erro.has_value()) {
              kLog.warn("Contas on-line indisponíveis: {}", erro->what());
              cb(false, {});
              return;
            }
            for (const auto& [caminho, ifaces] : objetos) {
              if (ehGoogle(ifaces)) {
                m_conta = sdbus::createProxy(m_bus.connection(), kGoa, caminho);
                pedirToken(cb);
                return;
              }
            }
            kLog.warn("nenhuma conta Google nas Contas on-line");
            cb(false, {});
          });
    } catch (const sdbus::Error& e) {
      kLog.warn("Contas on-line: {}", e.what());
      cb(false, {});
    }
  }

  void GoaToken::pedirToken(Resposta cb) {
    try {
      m_conta->callMethodAsync("GetAccessToken")
          .onInterface(kOAuth2)
          .uponReplyInvoke([this, cb = std::move(cb)](
                               std::optional<sdbus::Error> erro, const std::string& token, std::int32_t expiraEm
                           ) {
            if (erro.has_value()) {
              // a conta pode ter sido removida ou precisar de novo login nas Contas on-line
              kLog.warn("token do Google recusado pelas Contas on-line: {}", erro->what());
              m_conta.reset();
              esquecer();
              cb(false, {});
              return;
            }
            m_token = token;
            m_validade = std::chrono::steady_clock::now() + std::chrono::seconds(expiraEm);
            cb(true, m_token);
          });
    } catch (const sdbus::Error& e) {
      kLog.warn("Contas on-line: {}", e.what());
      m_conta.reset();
      cb(false, {});
    }
  }

} // namespace norvald
