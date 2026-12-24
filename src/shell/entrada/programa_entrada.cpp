#include "shell/entrada/programa_entrada.h"

#include "app/deferred_call_poll_source.h"
#include "app/timer_poll_source.h"
#include "core/input/key_modifiers.h"
#include "core/log.h"
#include "render/backend/render_backend.h"
#include "shell/entrada/aparencia_entrada.h"
#include "shell/entrada/app_entrada.h"
#include "shell/entrada/sessoes_entrada.h"
#include "shell/norvald/cofre_segredo.h"
#include "shell/norvald/norvald_estilo.h"
#include "wayland/key_repeat_poll_source.h"
#include "wayland/surface.h"
#include "wayland/wayland_seat.h"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <spawn.h>
#include <stdexcept>
#include <unistd.h>
#include <wayland-client-core.h>
#include <xkbcommon/xkbcommon-keysyms.h>

extern char** environ;

namespace norvald::entrada {

  namespace {
    constexpr Logger kLog("entrada");
    constexpr auto kPassoSinais = std::chrono::seconds(5);
    constexpr auto kPrazoOlho = std::chrono::seconds(10);
    constexpr auto kPrazoConfirmacao = std::chrono::seconds(5);
  } // namespace

  ProgramaEntrada::ProgramaEntrada(OpcoesEntrada opcoes)
      : m_opcoes(std::move(opcoes)), m_fluxo(m_opcoes.socket) {}

  ProgramaEntrada::~ProgramaEntrada() {
    if (m_trabalho.joinable()) {
      m_trabalho.join();
    }
    m_fluxo.cancelar();
    m_telas.clear();
  }

  void ProgramaEntrada::marcar(const char* nome) const {
    if (!m_opcoes.estado.empty()) {
      std::ofstream(m_opcoes.estado / nome) << "1\n";
    }
  }

  int ProgramaEntrada::rodar() {
    m_usuarios = UsuariosEntrada::listar(m_opcoes.passwd);
    if (!m_opcoes.usuario.empty()) {
      const auto it = std::ranges::find(m_usuarios, m_opcoes.usuario, &Usuario::login);
      if (it == m_usuarios.end()) {
        m_usuarios = {{.login = m_opcoes.usuario, .nome = m_opcoes.usuario}};
      } else {
        m_usuario = static_cast<std::size_t>(it - m_usuarios.begin());
      }
    }
    m_sessoes = SessoesEntrada::listar({"/usr/local/share/wayland-sessions", "/usr/share/wayland-sessions"});
    // sem gente ou sem sessão a tela não serve: o vigia cai na entrada de texto
    if (m_usuarios.empty() || m_sessoes.empty()) {
      kLog.error("sem usuários ({}) ou sem sessões ({})", m_usuarios.size(), m_sessoes.size());
      return kSaidaFalha;
    }
    m_sessao = SessoesEntrada::preferida(m_sessoes, m_opcoes.sessao);

    if (!m_wayland.connect()) {
      kLog.error("sem Wayland");
      return kSaidaFalha;
    }
    m_gl.initialize(m_wayland.display(), true);
    m_render.initialize(m_gl);
    m_texturas.initialize(m_gl.hasSharedContext() ? &m_gl : nullptr);
    if (!m_gl.hasSharedContext()) {
      m_texturas.setMakeCurrentCallback([this] { m_render.backend().makeCurrentNoSurface(); });
    }
    m_render.setAsyncTextureCache(&m_texturas);
    m_render.setTextFontFamily(norvald::estilo::fonteCorpo);
    vestir();

    m_wayland.setOutputChangeCallback([this] { m_refazerTelas = true; });
    m_wayland.setPointerEventCallback([this](const PointerEvent& ev) {
      for (const auto& tela : m_telas) {
        if (tela->ponteiro(ev)) {
          return;
        }
      }
    });
    m_wayland.setKeyboardEventCallback([this](const KeyboardEvent& ev) { tecla(ev); });
    m_wayland.setLockKeysChangeCallback([this] { publicar(); });

    abrirTelas();
    m_sinais.startRepeating(kPassoSinais, [this] {
      const SinaisMaquina sinais = SinaisMaquina::ler();
      for (const auto& tela : m_telas) {
        tela->conferirSinais(sinais);
      }
    });
    laco();
    return m_saida < 0 ? kSaidaFalha : m_saida;
  }

  void ProgramaEntrada::vestir() {
    m_fundo = AparenciaEntrada::aplicar(m_opcoes.aparencia, m_opcoes.pessoas / m_usuarios[m_usuario].login);
  }

  void ProgramaEntrada::abrirTelas() {
    m_refazerTelas = false;
    std::vector<wl_output*> saidas;
    for (const auto& saida : m_wayland.outputs()) {
      if (saida.done) {
        saidas.push_back(saida.output);
      }
    }
    // o compositor avisa mudanças que não mexem na lista; recriar aí só piscaria a tela
    if (saidas == m_saidas && !m_telas.empty()) {
      return;
    }
    m_saidas = saidas;
    m_telas.clear();
    const AcoesTela acoes{
        .entrar = [this] { entrar(); },
        .verSenha = [this] { verSenha(!m_vendo); },
        .trocarUsuario =
            [this] {
              if (!m_estado.ocupada && m_usuarios.size() > 1) {
                m_fluxo.cancelar();
                m_respondendo = false;
                m_perguntaSecreta = true;
                m_campo.limpar();
                m_vendo = false;
                m_estado.aviso.clear();
                m_usuario = (m_usuario + 1) % m_usuarios.size();
                vestir();
                m_saidas.clear(); // as telas renascem no laço com as cores da outra pessoa
                m_refazerTelas = true;
                publicar();
              }
            },
        .trocarSessao =
            [this] {
              if (!m_estado.ocupada) {
                m_sessao = (m_sessao + 1) % m_sessoes.size();
                publicar();
              }
            },
        .telaDeTexto = [this] { sair(kSaidaTelaDeTexto); },
        .reiniciar = [this] { energia("reboot", m_estado.confirmaReiniciar); },
        .desligar = [this] { energia("poweroff", m_estado.confirmaDesligar); },
    };
    for (wl_output* saida : saidas) {
      auto tela = std::make_unique<TelaEntrada>(m_wayland, m_render, saida, acoes, m_fundo);
      if (tela->abrir()) {
        m_telas.push_back(std::move(tela));
      }
    }
    publicar();
  }

  void ProgramaEntrada::publicar() {
    if (m_usuarios.empty()) {
      return;
    }
    m_estado.usuario = m_usuarios[m_usuario].nome;
    m_estado.variosUsuarios = m_usuarios.size() > 1;
    m_estado.sessao = sessaoAtual().nome;
    m_estado.variasSessoes = m_sessoes.size() > 1;
    // limpar o campo fecha o olho: a próxima senha nunca nasce à vista
    m_vendo = m_vendo && m_perguntaSecreta && !m_campo.vazio();
    const bool aVista = !m_perguntaSecreta || m_vendo;
    m_estado.secreta = m_perguntaSecreta;
    m_estado.vendo = m_vendo;
    m_estado.ocultos = aVista ? 0 : m_campo.caracteres();
    m_estado.aberto = aVista ? std::string(m_campo.texto()) : std::string();
    if (!m_respondendo) {
      m_estado.pergunta = "Senha";
    }
    EstadoTela visto = m_estado;
    if (visto.aviso.empty() && m_wayland.keyboardLockKeysState().capsLock) {
      visto.aviso = "Caps Lock ligado";
    }
    for (const auto& tela : m_telas) {
      tela->mostrar(visto);
    }
  }

  void ProgramaEntrada::verSenha(bool ver) {
    m_vendo = ver && !m_estado.ocupada;
    if (m_vendo) {
      m_fecharOlho.start(kPrazoOlho, [this] { verSenha(false); }); // ninguém esquece a senha na tela
    }
    publicar();
  }

  void ProgramaEntrada::tecla(const KeyboardEvent& ev) {
    if (!ev.pressed || ev.preedit) {
      return;
    }
    const bool ctrl = (ev.modifiers & KeyMod::Ctrl) != 0;
    if (ctrl && (ev.sym == XKB_KEY_t || ev.sym == XKB_KEY_T)) {
      sair(kSaidaTelaDeTexto); // vale mesmo com a tela preta
      return;
    }
    if (m_estado.ocupada) {
      return;
    }
    if (ev.sym == XKB_KEY_Return || ev.sym == XKB_KEY_KP_Enter) {
      entrar();
      return;
    }
    if (ev.sym == XKB_KEY_Escape && m_respondendo && m_campo.vazio()) {
      m_fluxo.cancelar(); // desiste da pergunta extra e volta à senha
      m_respondendo = false;
      m_perguntaSecreta = true;
      m_estado.aviso.clear();
    } else if (ev.sym == XKB_KEY_Escape || ev.sym == XKB_KEY_Delete || (ctrl && (ev.sym == XKB_KEY_u || ev.sym == XKB_KEY_BackSpace))) {
      m_campo.limpar();
    } else if (ev.sym == XKB_KEY_BackSpace) {
      m_campo.apagar();
    } else if (!ctrl && (ev.modifiers & KeyMod::Super) == 0 && ev.utf32 != 0) {
      m_campo.acrescentar(ev.utf32);
      m_estado.aviso.clear();
      m_estado.erro = false;
    }
    publicar();
  }

  void ProgramaEntrada::entrar() {
    if (m_estado.ocupada || (m_campo.vazio() && !m_respondendo)) {
      return;
    }
    if (m_trabalho.joinable()) {
      m_trabalho.join();
    }
    std::vector<std::uint8_t> bytes(m_campo.texto().begin(), m_campo.texto().end());
    norvald::CofreSegredo segredo;
    segredo.assumir(bytes);
    m_campo.limpar();
    m_estado.ocupada = true;
    m_estado.erro = false;
    m_estado.aviso.clear();
    const bool respondendo = m_respondendo;
    publicar();
    m_trabalho = std::jthread(
        [this, respondendo, segredo = std::move(segredo), login = m_usuarios[m_usuario].login,
         sessao = sessaoAtual()]() mutable {
          const ResultadoEntrada r = respondendo ? m_fluxo.responder(segredo.texto(), sessao)
                                                 : m_fluxo.entrar(login, segredo.texto(), sessao);
          segredo.limpar();
          DeferredCall::callLater([this, r] { concluir(r); });
        }
    );
  }

  void ProgramaEntrada::concluir(const ResultadoEntrada& r) {
    using Estado = ResultadoEntrada::Estado;
    m_respondendo = r.estado == Estado::Pergunta;
    m_perguntaSecreta = r.estado != Estado::Pergunta || r.secreta;
    if (r.estado == Estado::Iniciada) {
      // o greetd só abre a sessão quando esta tela sai (e a derruba se demorar 5 s)
      marcar("sessao");
      sair(kSaidaSessaoIniciada);
      return;
    }
    m_estado.ocupada = false;
    m_estado.erro = r.estado != Estado::Pergunta;
    if (r.estado == Estado::Pergunta) {
      m_estado.pergunta = r.mensagem;
      m_estado.aviso.clear();
    } else {
      m_estado.aviso = r.mensagem;
    }
    publicar();
  }

  void ProgramaEntrada::energia(const char* acao, bool& confirmacao) {
    if (!confirmacao) {
      m_estado.confirmaReiniciar = false;
      m_estado.confirmaDesligar = false;
      confirmacao = true;
      m_esquecer.start(kPrazoConfirmacao, [this] {
        m_estado.confirmaReiniciar = false;
        m_estado.confirmaDesligar = false;
        publicar();
      });
      publicar();
      return;
    }
    confirmacao = false;
    publicar();
    if (m_opcoes.ensaio) {
      kLog.info("ensaio: systemctl {}", acao);
      return;
    }
    std::string programa = "/usr/bin/systemctl";
    std::string verbo = acao;
    char* argv[] = {programa.data(), verbo.data(), nullptr};
    pid_t pid = 0;
    if (::posix_spawn(&pid, programa.c_str(), nullptr, nullptr, argv, environ) != 0) {
      m_estado.aviso = "Não deu para pedir ao sistema.";
      m_estado.erro = true;
      publicar();
    }
  }

  void ProgramaEntrada::sair(int codigo) {
    // "Tela de texto" com o greetd sem responder: esperar a conversa acabar prenderia a saída de emergência
    if (m_estado.ocupada && codigo == kSaidaTelaDeTexto) {
      std::_Exit(codigo);
    }
    if (m_saida < 0) {
      m_saida = codigo;
    }
  }

  void ProgramaEntrada::laco() {
    DeferredCallPollSource adiados;
    TimerPollSource relogios;
    KeyRepeatPollSource repeticao(m_wayland);
    const std::vector<PollSource*> fontes{&adiados, &relogios, &repeticao, &m_texturas};
    wl_display* display = m_wayland.display();
    while (m_saida < 0) {
      if (m_refazerTelas) {
        abrirTelas();
      }
      while (wl_display_prepare_read(display) != 0) {
        if (wl_display_dispatch_pending(display) < 0) {
          return;
        }
      }
      if (wl_display_flush(display) < 0 && errno != EAGAIN) {
        wl_display_cancel_read(display);
        return;
      }
      std::vector<pollfd> fds{{.fd = wl_display_get_fd(display), .events = POLLIN, .revents = 0}};
      std::vector<std::size_t> inicios;
      int espera = -1;
      for (PollSource* fonte : fontes) {
        inicios.push_back(fonte->addPollFds(fds));
        const int t = fonte->pollTimeoutMs();
        if (t >= 0 && (espera < 0 || t < espera)) {
          espera = t;
        }
      }
      if (Surface::hasPendingFrameWork() || Surface::hasPendingRenders()) {
        espera = 0;
      }
      if (::poll(fds.data(), fds.size(), espera) < 0 && errno != EINTR) {
        wl_display_cancel_read(display);
        return;
      }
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
      for (std::size_t i = 0; i < fontes.size(); ++i) {
        fontes[i]->dispatch(fds, inicios[i]);
      }
      Surface::drainPendingFrameWork();
      Surface::drainPendingRenders();
      if (!m_prontaMarcada && std::ranges::any_of(m_telas, [](const auto& t) { return t->desenhada(); })) {
        m_prontaMarcada = true;
        marcar("pronta");
      }
    }
  }

} // namespace norvald::entrada
