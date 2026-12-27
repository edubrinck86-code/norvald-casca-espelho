#include "apps/programa_app.h"

#include "app/shell_library.h"
#include "core/application_identity.h"
#include "core/deferred_call.h"
#include "core/log.h"
#include "security/secure_buffer.h"
#include "shell/norvald/encaixe_menu.h"
#include "wayland/surface.h"
#include "wayland/wayland_seat.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <clocale>
#include <csignal>
#include <cstdlib>
#include <exception>
#include <print>
#include <string_view>
#include <sys/prctl.h>
#include <unistd.h>
#include <utility>
#include <wayland-client-core.h>

namespace norvald::apps {

  namespace {
    constexpr Logger kLog("app");
    // fechada a janela, o programa ainda fica um pouco: termina gravações e reabre na hora
    constexpr auto kFolga = std::chrono::seconds(60);
    std::atomic<bool> g_encerrar{false};

    void aoSinal(int /*sinal*/) { g_encerrar = true; }

    std::string doAmbiente(const char* nome) {
      const char* v = std::getenv(nome);
      return v != nullptr ? std::string(v) : std::string();
    }

    std::string valor(const CanalApp::Opcoes& opcoes, const char* chave) {
      const auto i = opcoes.find(chave);
      return i == opcoes.end() ? std::string() : i->second;
    }
  } // namespace

  ProgramaApp::ProgramaApp(FichaApp ficha, const CriarApp& criar, bool residente)
      : m_ficha(std::move(ficha)), m_residente(residente), m_nucleo(m_ficha) {
    m_app = criar(m_nucleo, residente, [this](const std::string& pedido, const std::string& passe) {
      DeferredCall::callLater([this, pedido, passe] { abrirJanela({{"pedido", pedido}, {"passe", passe}}); });
    });
    m_nucleo.tema.setChangeCallback([this] {
      DeferredCall::callLater([this] {
        if (m_app->aberta()) {
          m_app->repintar();
        }
      });
    });
    m_nucleo.config.addReloadCallback([this] {
      if (m_tela != nullptr) {
        m_tela->vestirLetra();
      }
      if (m_app->aberta()) {
        m_app->refazer();
      }
    });
  }

  ProgramaApp::~ProgramaApp() {
    m_nucleo.tema.setChangeCallback(nullptr);
    m_canal.reset();
    if (m_tela != nullptr) {
      m_tela->wayland.setPointerEventCallback({});
      m_tela->wayland.setKeyboardEventCallback({});
    }
    m_app.reset();
    m_tela.reset();
  }

  int ProgramaApp::rodar(bool abrir, const CanalApp::Opcoes& opcoes) {
    m_canal = std::make_unique<CanalApp>(m_ficha, m_nucleo.barramento);
    const bool dono = m_canal->assumir({
        // fora da resposta do barramento: abrir a janela demora mais do que quem chamou precisa esperar
        .abrir = [this](const CanalApp::Opcoes& o) { DeferredCall::callLater([this, o] { abrirJanela(o); }); },
        .porta =
            [this](const std::string& pedido, std::function<void(std::string)> responder) {
              contarFolga();
              m_app->porta(pedido, std::move(responder));
            },
    });
    if (!dono) {
      return 0; // outro nasceu ao mesmo tempo e já atende
    }
    if (abrir) {
      abrirJanela(opcoes);
      if (!m_app->aberta()) {
        return 1;
      }
    }
    contarFolga();
    laco();
    return 0;
  }

  bool ProgramaApp::ligarTela(const CanalApp::Opcoes& opcoes) {
    if (m_tela != nullptr) {
      return true;
    }
    if (const auto tela = valor(opcoes, "tela"); !tela.empty()) {
      ::setenv("WAYLAND_DISPLAY", tela.c_str(), 1);
    }
    try {
      m_tela = std::make_unique<TelaApp>(m_nucleo);
    } catch (const std::exception& e) {
      kLog.error("sem tela: {}", e.what());
      return false;
    }
    m_tela->wayland.setPointerEventCallback([this](const PointerEvent& ev) {
      if (!EncaixeMenu::instance().onPointerEvent(ev)) {
        (void)m_app->ponteiro(ev);
      }
    });
    m_tela->wayland.setKeyboardEventCallback([this](const KeyboardEvent& ev) {
      if (m_app->aberta() && m_app->superficie() == m_tela->wayland.lastKeyboardSurface()) {
        m_app->tecla(ev);
      }
    });
    m_app->ligarTela(*m_tela);
    return true;
  }

  void ProgramaApp::abrirJanela(const CanalApp::Opcoes& opcoes) {
    if (!ligarTela(opcoes)) {
      return;
    }
    m_folga.stop();
    m_app->abrir(valor(opcoes, "pedido"));
    m_tinhaJanela = m_app->aberta();
    if (const auto passe = valor(opcoes, "passe"); !passe.empty() && m_app->aberta()) {
      m_tela->wayland.activateSurfaceWithToken(m_app->superficie(), passe);
    }
  }

  void ProgramaApp::contarFolga() {
    if (m_residente || m_app->aberta()) {
      return;
    }
    m_folga.start(kFolga, [this] {
      if (m_app->aberta()) {
        return;
      }
      if (m_app->ocupado()) {
        contarFolga();
        return;
      }
      m_sair = true;
    });
  }

  std::vector<PollSource*> ProgramaApp::fontes() {
    std::vector<PollSource*> f{&m_adiados, &m_relogios};
    std::ranges::copy(m_nucleo.fontes(), std::back_inserter(f));
    std::ranges::copy(m_app->fontes(), std::back_inserter(f));
    if (m_tela != nullptr) {
      std::ranges::copy(m_tela->fontes(), std::back_inserter(f));
    }
    return f;
  }

  void ProgramaApp::laco() {
    while (!m_sair && !g_encerrar) {
      wl_display* display = m_tela != nullptr ? m_tela->wayland.display() : nullptr;
      if (display != nullptr) {
        while (wl_display_prepare_read(display) != 0) {
          if (wl_display_dispatch_pending(display) < 0) {
            return;
          }
        }
        if (wl_display_flush(display) < 0 && errno != EAGAIN) {
          wl_display_cancel_read(display);
          return; // o compositor saiu: fim de sessão
        }
      }
      // sem tela, o -1 deixa o lugar vazio no poll e a conta dos índices continua a mesma
      std::vector<pollfd> fds{
          {.fd = display != nullptr ? wl_display_get_fd(display) : -1, .events = POLLIN, .revents = 0}
      };
      int espera = m_fontes.preparar(fontes(), fds);
      if (Surface::hasPendingFrameWork() || Surface::hasPendingRenders()) {
        espera = 0;
      }
      const int prontos = ::poll(fds.data(), fds.size(), espera);
      if (prontos < 0) {
        if (display != nullptr) {
          wl_display_cancel_read(display);
        }
        if (errno == EINTR) {
          continue;
        }
        kLog.error("poll falhou: {}", errno);
        return;
      }
      if (display != nullptr) {
        if ((fds[0].revents & POLLIN) != 0) {
          if (wl_display_read_events(display) < 0) {
            return;
          }
        } else {
          wl_display_cancel_read(display);
        }
        if (wl_display_dispatch_pending(display) < 0 || (fds[0].revents & (POLLHUP | POLLERR)) != 0) {
          return;
        }
      }
      m_fontes.despachar(fds);
      Surface::drainPendingFrameWork();
      Surface::drainPendingRenders();
      if (std::exchange(m_tinhaJanela, m_app->aberta()) && !m_tinhaJanela) {
        contarFolga();
      }
    }
  }

  int ProgramaApp::principal(int argc, char** argv, const FichaApp& ficha, const CriarApp& criar) {
    std::setlocale(LC_ALL, "");
    std::setlocale(LC_NUMERIC, "C");
    configureSharedLibrary();
    // a sessão de testes tem NOCTALIA_CONFIG_HOME de outra casca; os apps leem sempre o ajuste do Norvald
    setApplicationIdentity({.name = "noctalia", .envPrefix = "NORVALD"});
    initLogLevelFromEnvironment();

    bool fundo = false;
    bool chamado = false; // nasceu para responder uma pergunta: não abre janela e sai depois da folga
    std::string pedido;
    for (int i = 1; i < argc; ++i) {
      const std::string_view a = argv[i];
      if (a == "--fundo") {
        fundo = true;
      } else if (a == "--chamado") {
        chamado = true;
      } else if (a == "--porta" && i + 1 < argc) {
        const auto resposta = CanalApp::pedirPorta(ficha, argv[i + 1]);
        if (!resposta) {
          return 1;
        }
        std::print("{}", *resposta);
        return 0;
      } else if (a.starts_with("--")) {
        std::println(stderr, "uso: {} [--fundo | --chamado | --porta '<json>' | o que abrir]", ficha.id);
        return a == "--help" ? 0 : 2;
      } else {
        pedido = a;
      }
    }

    const CanalApp::Opcoes opcoes{
        {"pedido", pedido}, {"passe", doAmbiente("XDG_ACTIVATION_TOKEN")}, {"tela", doAmbiente("WAYLAND_DISPLAY")}
    };
    if (!fundo && !chamado && CanalApp::pedirParaAbrir(ficha, opcoes)) {
      return 0;
    }
    ::unsetenv("XDG_ACTIVATION_TOKEN"); // vale uma vez; não pode passar para o navegador aberto daqui

    if (ficha.guardaSegredo) {
      (void)::prctl(PR_SET_DUMPABLE, 0);
    }
    if (!security::initializeSecurityPrimitives()) {
      kLog.error("libsodium não iniciou");
      return 1;
    }
    std::signal(SIGTERM, aoSinal);
    std::signal(SIGINT, aoSinal);
    std::signal(SIGPIPE, SIG_IGN);
    if (const auto casa = doAmbiente("HOME"); !casa.empty() && ::chdir(casa.c_str()) != 0) {
      kLog.debug("sem acesso a {}", casa);
    }
    try {
      ProgramaApp programa(ficha, criar, fundo);
      return programa.rodar(!fundo && !chamado, opcoes);
    } catch (const std::exception& e) {
      kLog.error("{}: {}", ficha.id, e.what());
      return 1;
    }
  }

} // namespace norvald::apps
