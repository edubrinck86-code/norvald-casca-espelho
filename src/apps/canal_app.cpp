#include "apps/canal_app.h"

#include "core/log.h"
#include "dbus/session_bus.h"

#include <chrono>
#include <sdbus-c++/sdbus-c++.h>

namespace norvald::apps {

  namespace {
    constexpr Logger kLog("canal");
    const sdbus::ObjectPath kCaminho{"/br/com/norvald/App"};
    constexpr auto kInterface = "br.com.norvald.App";
    constexpr auto kPrazoAbrir = std::chrono::seconds(5);
    // a primeira leitura do Google entra aqui; quem chama (norvald-porta) espera 15 s
    constexpr auto kPrazoPorta = std::chrono::seconds(14);
  } // namespace

  CanalApp::CanalApp(const FichaApp& ficha, SessionBus& barramento) : m_ficha(ficha), m_barramento(barramento) {}

  CanalApp::~CanalApp() {
    if (!m_dono) {
      return;
    }
    try {
      m_barramento.connection().releaseName(sdbus::ServiceName{m_ficha.barramento});
    } catch (const sdbus::Error& e) {
      kLog.debug("ao soltar o nome: {}", e.what());
    }
  }

  bool CanalApp::assumir(Ganchos ganchos) {
    m_ganchos = std::move(ganchos);
    m_objeto = sdbus::createObject(m_barramento.connection(), kCaminho);
    m_objeto
        ->addVTable(
            sdbus::registerMethod("Abrir").withInputParamNames("opcoes").implementedAs([this](const Opcoes& opcoes) {
              m_ganchos.abrir(opcoes);
            }),
            sdbus::registerMethod("Porta")
                .withInputParamNames("pedido")
                .withOutputParamNames("resposta")
                .implementedAs([this](sdbus::Result<std::string>&& resultado, std::string pedido) {
                  auto fim = std::make_shared<sdbus::Result<std::string>>(std::move(resultado));
                  m_ganchos.porta(pedido, [fim](std::string resposta) { fim->returnResults(resposta); });
                })
        )
        .forInterface(kInterface);
    try {
      m_barramento.connection().requestName(sdbus::ServiceName{m_ficha.barramento});
      m_dono = true;
    } catch (const sdbus::Error& e) {
      kLog.info("{} já está em uso: {}", m_ficha.barramento, e.what());
      m_objeto.reset();
    }
    return m_dono;
  }

  bool CanalApp::pedirParaAbrir(const FichaApp& ficha, const Opcoes& opcoes) {
    try {
      auto conexao = sdbus::createSessionBusConnection();
      auto barramento = sdbus::createProxy(
          *conexao, sdbus::ServiceName{"org.freedesktop.DBus"}, sdbus::ObjectPath{"/org/freedesktop/DBus"}
      );
      bool rodando = false;
      barramento->callMethod("NameHasOwner")
          .onInterface("org.freedesktop.DBus")
          .withArguments(ficha.barramento)
          .storeResultsTo(rodando);
      if (!rodando) {
        return false; // quem foi chamado abre a janela com o ambiente certo, em vez de o barramento acordar outro
      }
      auto app = sdbus::createProxy(*conexao, sdbus::ServiceName{ficha.barramento}, kCaminho);
      app->callMethod("Abrir").onInterface(kInterface).withTimeout(kPrazoAbrir).withArguments(opcoes);
      return true;
    } catch (const sdbus::Error& e) {
      kLog.warn("{} não atendeu: {}", ficha.barramento, e.what());
      return false;
    }
  }

  std::optional<std::string> CanalApp::pedirPorta(const FichaApp& ficha, const std::string& pedido) {
    try {
      auto conexao = sdbus::createSessionBusConnection();
      auto app = sdbus::createProxy(*conexao, sdbus::ServiceName{ficha.barramento}, kCaminho);
      std::string resposta;
      app->callMethod("Porta")
          .onInterface(kInterface)
          .withTimeout(kPrazoPorta)
          .withArguments(pedido)
          .storeResultsTo(resposta);
      return resposta;
    } catch (const sdbus::Error& e) {
      kLog.warn("a porta de {} não atendeu: {}", ficha.barramento, e.what());
      return std::nullopt;
    }
  }

} // namespace norvald::apps
