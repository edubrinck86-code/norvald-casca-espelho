#include "shell/norvald/contas_online.h"

#include "core/log.h"
#include "dbus/session_bus.h"
#include "shell/norvald/contas_logica.h"

#include <map>
#include <optional>
#include <sdbus-c++/sdbus-c++.h>

namespace norvald {
  namespace {

    constexpr Logger kLog("contas");

    const sdbus::ServiceName kGoa{"org.gnome.OnlineAccounts"};
    const sdbus::ObjectPath kRaiz{"/org/gnome/OnlineAccounts"};
    constexpr auto kObjectManager = "org.freedesktop.DBus.ObjectManager";
    constexpr auto kConta = "org.gnome.OnlineAccounts.Account";

    using Propriedades = std::map<std::string, sdbus::Variant>;
    using Interfaces = std::map<std::string, Propriedades>;
    using Objetos = std::map<sdbus::ObjectPath, Interfaces>;

    template <typename T>
    std::optional<T> ler(const Propriedades& p, const char* nome) {
      const auto it = p.find(nome);
      if (it == p.end()) {
        return std::nullopt;
      }
      try {
        return it->second.get<T>();
      } catch (const sdbus::Error&) {
        return std::nullopt;
      }
    }

  } // namespace

  ContasOnline::ContasOnline(SessionBus& bus) : m_bus(bus) {}

  ContasOnline::~ContasOnline() = default;

  void ContasOnline::listar(Resposta cb) {
    try {
      if (m_raiz == nullptr) {
        m_raiz = sdbus::createProxy(m_bus.connection(), kGoa, kRaiz);
      }
      m_raiz->callMethodAsync("GetManagedObjects")
          .onInterface(kObjectManager)
          .uponReplyInvoke([cb = std::move(cb)](std::optional<sdbus::Error> erro, const Objetos& objetos) {
            if (erro.has_value()) {
              kLog.warn("Contas on-line indisponíveis: {}", erro->what());
              cb(false, {});
              return;
            }
            std::vector<ContaOnline> contas;
            for (const auto& [caminho, ifaces] : objetos) {
              const auto it = ifaces.find(kConta);
              if (it == ifaces.end()) {
                continue;
              }
              const Propriedades& p = it->second;
              ContaOnline c;
              c.caminho = std::string(caminho);
              c.provedor = ler<std::string>(p, "ProviderName").value_or("Conta");
              c.identidade = ler<std::string>(p, "PresentationIdentity").value_or("");
              c.precisaLogin = ler<bool>(p, "AttentionNeeded").value_or(false);
              // o que está ligado na conta (as Contas on-line guardam "desligado"); Tarefas vem junto da Agenda
              if (!ler<bool>(p, "CalendarDisabled").value_or(true)) {
                c.usos.emplace_back("Agenda");
                c.usos.emplace_back("Tarefas");
              }
              if (!ler<bool>(p, "MailDisabled").value_or(true)) {
                c.usos.emplace_back("E-mail");
              }
              if (!ler<bool>(p, "FilesDisabled").value_or(true)) {
                c.usos.emplace_back("Drive no Arquivos");
              }
              if (!ler<bool>(p, "ContactsDisabled").value_or(true)) {
                c.usos.emplace_back("Contatos");
              }
              contas.push_back(std::move(c));
            }
            cb(true, std::move(contas));
          });
    } catch (const sdbus::Error& e) {
      kLog.warn("Contas on-line: {}", e.what());
      cb(false, {});
    }
  }

  void ContasOnline::reconectar(const std::string& caminho, RespostaReconexao cb) {
    if (!ContasLogica::caminhoValido(caminho)) {
      cb(false, "conta inválida");
      return;
    }
    if (m_reconectando) {
      cb(false, "já reconectando");
      return;
    }
    try {
      m_conta = sdbus::createProxy(m_bus.connection(), kGoa, sdbus::ObjectPath{caminho});
      m_reconectando = true;
      m_conta->callMethodAsync("EnsureCredentials")
          .onInterface(kConta)
          .uponReplyInvoke([this, cb = std::move(cb)](std::optional<sdbus::Error> erro, std::int32_t /*expiraEm*/) {
            m_reconectando = false;
            if (erro.has_value()) {
              kLog.warn("EnsureCredentials recusado: {}", erro->what());
              cb(false, erro->what());
              return;
            }
            cb(true, {});
          });
    } catch (const sdbus::Error& e) {
      m_reconectando = false;
      kLog.warn("Contas on-line: {}", e.what());
      cb(false, e.what());
    }
  }

} // namespace norvald
