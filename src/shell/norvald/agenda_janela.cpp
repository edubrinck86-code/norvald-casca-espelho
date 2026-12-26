#include "shell/norvald/agenda_janela.h"

#include "shell/norvald/janela_padrao.h"

#include "config/config_service.h"
#include "core/deferred_call.h"
#include "core/input/key_modifiers.h"
#include "core/input/key_symbols.h"
#include "core/log.h"
#include "render/render_context.h"
#include "shell/norvald/agenda_fonte_demo.h"
#include "shell/norvald/agenda_fonte_google.h"
#include "shell/norvald/agenda_pecas.h"
#include "shell/tooltip/tooltip_manager.h"
#include "ui/controls/flex.h"
#include "ui/controls/input.h"
#include "ui/controls/label.h"
#include "wayland/wayland_connection.h"
#include "wayland/wayland_seat.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <linux/input-event-codes.h>
#include <string_view>

namespace e = norvald::estilo;
namespace ag = norvald::agenda;
using std::chrono::days;

namespace {
  constexpr Logger kLog("agenda");
  // #j-agenda: 1120×620 no protótipo; um pouco mais alto porque a tela de verdade tem barra e dock
  constexpr float kLargura = 1120.0F;
  constexpr float kAltura = 700.0F;
  constexpr float kLarguraLateral = 218.0F;
  constexpr float kLarguraComLateral = 860.0F;
  constexpr std::string_view kEstado = "norvald_agenda";

  ag::Instante agora() { return std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now()); }
} // namespace

NorvaldAgendaJanela::~NorvaldAgendaJanela() {
  *m_vivo = false;
  destruir();
  m_surface.reset();
}

void NorvaldAgendaJanela::initialize(WaylandConnection& wayland, RenderContext* render, ConfigService* config,
                                     HttpClient* http, CalendarService* calendario, norvald::GoaToken* token) {
  m_wayland = &wayland;
  m_render = render;
  m_config = config;
  const char* demo = std::getenv("NORVALD_DEMO");
  m_demo = demo != nullptr && std::string_view(demo) == "1";
  const ag::Fuso fuso = ag::fusoLocal();
  m_ref = m_mini = ag::paraLocal(fuso, agora()).dia;

  std::unique_ptr<ag::Fonte> fonte;
  if (m_demo || http == nullptr) {
    // demonstração: nada de rede, de conta nem de token
    fonte = std::make_unique<ag::FonteDemo>(fuso, m_ref);
  } else {
    fonte = std::make_unique<ag::FonteGoogle>(calendario, *http, token, fuso);
  }
  m_servico = std::make_unique<ag::Servico>(std::move(fonte), fuso);
  if (m_config != nullptr && !m_demo) {
    const auto salvo = nlohmann::json::parse(m_config->stateString(kEstado, "escondidas").value_or("[]"), nullptr, false);
    std::set<std::string> ids;
    if (salvo.is_array()) {
      for (const auto& v : salvo) {
        if (v.is_string()) {
          ids.insert(v.get<std::string>());
        }
      }
    }
    m_servico->escondidasIniciais(std::move(ids));
    m_servico->origens().carregar(m_config->stateString(kEstado, "origens").value_or("{}"));
    m_servico->origens().aoGravar([this](const std::string& json) {
      m_config->setStateString(kEstado, "origens", json);
    });
  }
  m_servico->aoMudar([this] {
    if (aberta()) {
      // quem está escrevendo (editor, criação) não é refeito por baixo
      sujar(true, true, true, m_sobre != Sobre::Editor && m_sobre != Sobre::Criar);
    }
  });
}

float NorvaldAgendaJanela::escala() const {
  return m_config != nullptr ? std::max(0.1F, m_config->config().accessibility.uiScale) : 1.0F;
}

NorvaldAgendaJanela::Dia NorvaldAgendaJanela::hoje() const { return ag::paraLocal(m_servico->fuso(), agora()).dia; }

int NorvaldAgendaJanela::minutoAgora() const { return ag::paraLocal(m_servico->fuso(), agora()).minuto; }

bool NorvaldAgendaJanela::ownsKeyboardSurface(wl_surface* surface) const noexcept {
  return aberta() && surface != nullptr && surface == m_surface->wlSurface();
}

void NorvaldAgendaJanela::depois(std::function<void()> fn) {
  DeferredCall::callLater([vivo = std::weak_ptr<bool>(m_vivo), fn = std::move(fn)] {
    if (const auto v = vivo.lock(); v && *v) {
      fn();
    }
  });
}

void NorvaldAgendaJanela::abrir(const std::string& data) {
  if (m_servico == nullptr) {
    return;
  }
  if (const auto d = ag::deIsoData(data)) {
    m_ref = m_mini = *d;
    m_rolarParaCedo = true;
  }
  m_servico->fonte().atualizar();
  if (aberta() || m_wayland == nullptr || m_render == nullptr || !m_wayland->hasXdgShell()) {
    sujar(true, true, true, false);
    return;
  }

  wl_output* saida = m_wayland->lastPointerOutput();
  m_surface = std::make_unique<ToplevelSurface>(*m_wayland);
  m_surface->setRenderContext(m_render);
  m_surface->setClosedCallback([this] {
    destruir();
    m_surface.reset();
  });
  m_surface->setConfigureCallback([this](std::uint32_t, std::uint32_t) {
    if (m_surface != nullptr) {
      sujar(false, false, true, true);
    }
  });
  m_surface->setPrepareFrameCallback([this](bool atualizar, bool layout) { prepareFrame(atualizar, layout); });
  m_surface->setUpdateCallback([] {});

  const float s = escala();
  ToplevelSurfaceConfig cfg{
      .width = static_cast<std::uint32_t>(std::round(kLargura * s)),
      .height = static_cast<std::uint32_t>(std::round(kAltura * s)),
      .minWidth = static_cast<std::uint32_t>(std::round(norvald::janela::kLarguraMinima * s)),
      .minHeight = static_cast<std::uint32_t>(std::round(520 * s)),
      .title = "Agenda",
      .appId = "norvald-agenda",
  };
  if (!m_surface->initialize(saida, cfg)) {
    kLog.warn("agenda: não deu para criar a janela");
    m_surface.reset();
    return;
  }
  m_ponteiroDentro = false;
  m_rolarParaCedo = true;
  m_relogio.startRepeating(std::chrono::seconds(60), [this] { sujar(false, false, true, false); });
}

void NorvaldAgendaJanela::fechar() {
  if (m_surface != nullptr) {
    m_surface->close();
  }
}

void NorvaldAgendaJanela::destruir() {
  m_relogio.stop();
  m_entrada.pointerLeave();
  m_entrada.setSceneRoot(nullptr);
  if (m_surface != nullptr) {
    m_surface->setSceneRoot(nullptr);
  }
  m_alvos.clear();
  m_colunas.clear();
  m_arrasto.reset();
  m_sobre = Sobre::Nada;
  m_ladoNo = m_ladoFio = nullptr;
  m_raiz = m_lateral = m_principal = m_barra = m_ferramentas = m_modos = m_aviso = nullptr;
  m_titulo = m_resumo = nullptr;
  m_campoBusca = m_focar = nullptr;
  m_area = m_vistaNo = m_conteudoGrade = m_sobreNo = m_cartaoSobre = m_desfazerNo = m_fantasma = nullptr;
  m_rolagem = nullptr;
  m_busca.clear();
  m_cena.reset();
  m_sujoBarra = m_sujoLateral = m_sujoVista = m_sujoSobre = true;
}

void NorvaldAgendaJanela::sujar(bool barra, bool lateral, bool vista, bool sobre) {
  m_sujoBarra = m_sujoBarra || barra;
  m_sujoLateral = m_sujoLateral || lateral;
  m_sujoVista = m_sujoVista || vista;
  m_sujoSobre = m_sujoSobre || sobre;
  if (m_surface != nullptr) {
    m_surface->requestLayout();
  }
}

// ---------------------------------------------------------------- navegação

NorvaldAgendaJanela::Dia NorvaldAgendaJanela::primeiroDiaVisivel() const {
  switch (m_vista) {
  case Vista::Semana:
    return ag::inicioDaSemana(m_ref);
  case Vista::Mes:
    return ag::inicioDaGradeDoMes(m_ref);
  default:
    return m_ref;
  }
}

NorvaldAgendaJanela::Dia NorvaldAgendaJanela::ultimoDiaVisivel() const {
  switch (m_vista) {
  case Vista::Semana:
    return ag::inicioDaSemana(m_ref) + days(6);
  case Vista::Mes:
    return ag::inicioDaGradeDoMes(m_ref) + days(41);
  case Vista::Programacao:
    // buscando, olha um ano à frente
    return m_ref + days(m_busca.empty() ? 44 : 365);
  default:
    return m_ref;
  }
}

void NorvaldAgendaJanela::trocarVista(Vista v) {
  fecharSobre();
  m_vista = v;
  m_foco = -1;
  m_rolarParaCedo = true;
  sujar(true, true, true, true);
}

void NorvaldAgendaJanela::irParaDia(Dia d, bool emVistaDia) {
  fecharSobre();
  m_ref = m_mini = d;
  if (emVistaDia) {
    m_vista = Vista::Dia;
    m_rolarParaCedo = true;
  }
  m_foco = -1;
  sujar(true, true, true, true);
}

void NorvaldAgendaJanela::andar(int passos) {
  Dia novo = m_ref;
  switch (m_vista) {
  case Vista::Semana:
    novo += days(7 * passos);
    break;
  case Vista::Dia:
    novo += days(passos);
    break;
  case Vista::Mes:
    novo = ag::somarMeses(m_ref, passos);
    break;
  case Vista::Programacao:
    novo += days(30 * passos);
    break;
  }
  irParaDia(novo, false);
}

void NorvaldAgendaJanela::focarProximoEvento(int passo) {
  const int n = static_cast<int>(m_visiveis.size());
  if (n == 0) {
    return;
  }
  m_foco = m_foco < 0 ? (passo > 0 ? 0 : n - 1) : (m_foco + passo + n) % n;
  Ancora a{.x = 300 * escala(), .y = 160 * escala()};
  for (const auto& alvo : m_alvos) {
    if (alvo.tipo == Alvo::Tipo::Evento && alvo.evento == m_foco) {
      a = ancoraDe(alvo.no);
      break;
    }
  }
  abrirBalao(m_visiveis[static_cast<std::size_t>(m_foco)], a);
}

// ---------------------------------------------------------------- cena

void NorvaldAgendaJanela::prepareFrame(bool /*needsUpdate*/, bool /*needsLayout*/) {
  if (m_render == nullptr || m_surface == nullptr) return;
  const auto largura = static_cast<float>(m_surface->width());
  const auto altura = static_cast<float>(m_surface->height());
  if (largura <= 0 || altura <= 0) return;

  m_render->makeCurrent(m_surface->renderTarget());
  Renderer& renderer = m_surface->renderTarget().renderer();

  if (m_cena == nullptr) {
    montar(largura, altura);
  }
  m_cena->setSize(largura, altura);
  m_cena->children().front()->setSize(largura, altura); // o vidro
  m_raiz->setSize(largura, altura);

  // meia tela: a lateral sai e a semana fica com o espaço, senão o título caía em cima da busca
  if (const bool cabe = largura >= kLarguraComLateral * escala(); cabe != m_ladoNo->visible()) {
    for (Node* n : {m_ladoNo, m_ladoFio}) {
      n->setVisible(cabe);
      n->setParticipatesInLayout(cabe);
    }
    m_sujoBarra = m_sujoVista = true;
  }
  if (m_sujoBarra) refazerBarra();
  if (m_sujoLateral) refazerLateral();
  refazerAviso();
  m_raiz->layout(renderer);

  // a vista não se refaz no meio de um arrasto: o alvo sumiria debaixo do ponteiro
  if (m_sujoVista && !m_arrasto) {
    m_sujoVista = false;
    refazerVista(renderer, m_area->width(), m_area->height());
  } else if (m_vistaNo != nullptr) {
    m_vistaNo->layout(renderer);
  }
  if (m_sujoSobre) {
    m_sujoSobre = false;
    refazerSobre(renderer, largura, altura);
  } else if (m_sobreNo != nullptr) {
    m_sobreNo->layout(renderer);
  }
  refazerDesfazer(renderer, largura, altura);
  if (m_focar != nullptr) {
    m_entrada.setFocus(m_focar->inputArea());
    m_focar = nullptr;
  }
}

void NorvaldAgendaJanela::montar(float largura, float altura) {
  const float s = escala();
  m_cena = ui::node({});
  m_cena->setSize(largura, altura);
  m_cena->addChild(ui::box({.width = largura, .height = altura,
                            .configure = [s](Box& b) { norvald::janela::fundo(b, s); }}));

  auto raiz = ui::column({.out = &m_raiz, .align = FlexAlign::Stretch, .gap = 0.0F, .width = largura,
                          .height = altura});
  // .titulo: nome em Caslon à esquerda, botões da janela à direita
  raiz->addChild(ui::row({.out = &m_barra, .align = FlexAlign::Center, .gap = e::rColado * s,
                          .paddingH = norvald::janela::kRespiroBarra * s,
                          .height = norvald::janela::kAlturaBarra * s}));
  raiz->addChild(ui::separator({.color = e::linha(), .thickness = 1.0F, .spacing = 0.0F}));
  auto corpo = ui::row({.align = FlexAlign::Stretch, .gap = 0.0F, .flexGrow = 1.0F});
  auto lateral = ui::scrollView({.scrollbarVisible = false, .width = kLarguraLateral * s});
  m_lateral = lateral->content();
  m_lateral->setAlign(FlexAlign::Stretch);
  m_lateral->setGap(0.0F);
  m_lateral->setPadding(10 * s, 10 * s);
  m_ladoNo = corpo->addChild(std::move(lateral));
  m_ladoFio = corpo->addChild(ui::box({.fill = e::linha(), .width = 1.0F}));
  auto principal = ui::column({.out = &m_principal, .align = FlexAlign::Stretch, .gap = 0.0F, .flexGrow = 1.0F});
  // .ag-main .tb: Hoje ‹ ›, o período, a busca e os modos
  principal->addChild(ui::row({.out = &m_ferramentas, .align = FlexAlign::Center, .gap = e::rColado * s,
                               .paddingH = e::rBloco * s, .height = 46 * s}));
  principal->addChild(ui::separator({.color = e::linha(), .thickness = 1.0F, .spacing = 0.0F}));
  principal->addChild(ui::row({.out = &m_aviso, .align = FlexAlign::Center, .gap = e::rGrupo * s,
                               .paddingH = e::rBloco * s}));
  principal->addChild(ui::node({.out = &m_area, .flexGrow = 1.0F, .clipChildren = true}));
  corpo->addChild(std::move(principal));
  raiz->addChild(std::move(corpo));
  m_cena->addChild(std::move(raiz));

  m_entrada.setTextInputContext(m_surface->wlSurface(), m_wayland->textInputService());
  m_entrada.setCursorShapeCallback([this](std::uint32_t serial, std::uint32_t forma) {
    m_wayland->setCursorShape(serial, forma);
  });
  m_entrada.setHoverChangeCallback([this](InputArea*, InputArea* proximo) {
    if (m_surface != nullptr) {
      TooltipManager::instance().onHoverChange(proximo, m_surface->xdgSurface(),
                                               m_wayland->outputForSurface(m_surface->wlSurface()));
    }
  });
  m_entrada.setSceneRoot(m_cena.get());
  m_surface->setSceneRoot(m_cena.get());
  m_sujoBarra = m_sujoLateral = m_sujoVista = m_sujoSobre = true;
}

// ---------------------------------------------------------------- entrada

const NorvaldAgendaJanela::Alvo* NorvaldAgendaJanela::alvoEm(float x, float y) const {
  // o que rola só vale dentro da janela de rolagem
  float rx = 0, ry = 0, rl = 0, ra = 0;
  if (m_rolagem != nullptr) {
    Node::absolutePosition(m_rolagem, rx, ry);
    rl = m_rolagem->width();
    ra = m_rolagem->height();
  }
  for (auto it = m_alvos.rbegin(); it != m_alvos.rend(); ++it) {
    float ax = 0, ay = 0;
    Node::absolutePosition(it->no, ax, ay);
    if (x < ax || y < ay || x >= ax + it->no->width() || y >= ay + it->no->height()) {
      continue;
    }
    bool rolavel = false;
    for (const Node* n = it->no; n != nullptr; n = n->parent()) {
      rolavel = rolavel || n == m_rolagem;
    }
    if (rolavel && (x < rx || y < ry || x >= rx + rl || y >= ry + ra)) {
      continue;
    }
    return &*it;
  }
  return nullptr;
}

bool NorvaldAgendaJanela::onPointerEvent(const PointerEvent& event) {
  if (!aberta()) return false;
  const bool nesta = event.surface != nullptr && event.surface == m_surface->wlSurface();
  if (!nesta && !m_ponteiroDentro) return false;
  const auto x = static_cast<float>(event.sx);
  const auto y = static_cast<float>(event.sy);
  if (nesta && !m_arrasto && m_bordas.tratar(event, *m_surface, m_entrada, *m_wayland, escala())) {
    if (m_cena != nullptr && m_cena->paintDirty()) m_surface->requestRedraw();
    return true;
  }
  const auto dentro = [&](const Node* no) {
    if (no == nullptr) return false;
    float ax = 0, ay = 0;
    Node::absolutePosition(no, ax, ay);
    return x >= ax && y >= ay && x < ax + no->width() && y < ay + no->height();
  };
  switch (event.type) {
  case PointerEvent::Type::Enter:
    m_ponteiroDentro = true;
    m_entrada.pointerEnter(x, y, event.serial);
    break;
  case PointerEvent::Type::Leave:
    m_ponteiroDentro = false;
    m_entrada.pointerLeave();
    break;
  case PointerEvent::Type::Motion:
    m_entrada.pointerMotion(x, y, m_wayland->lastInputSerial());
    if (m_arrasto) arrastar(x, y);
    break;
  case PointerEvent::Type::Button: {
    m_entrada.pointerMotion(x, y, event.serial);
    if (event.button == BTN_LEFT && !event.pressed && m_arrasto) {
      soltar(x, y);
      return true;
    }
    if (event.button == BTN_LEFT && event.pressed && m_cena != nullptr) {
      // balão, criação e pergunta: clique fora fecha e não faz mais nada
      if ((m_sobre == Sobre::Balao || m_sobre == Sobre::Criar || m_sobre == Sobre::Pergunta)
          && !dentro(m_cartaoSobre)) {
        fecharSobre();
        return true;
      }
      if (m_sobre == Sobre::Nada && !dentro(m_desfazerNo) && apertar(x, y)) {
        return true;
      }
    }
    float bx = 0, by = 0;
    if (m_barra != nullptr) Node::absolutePosition(m_barra, bx, by);
    if (event.pressed && event.button == BTN_LEFT && m_entrada.hoveredArea() == nullptr && m_barra != nullptr
        && y < by + m_barra->height() && m_sobre == Sobre::Nada) {
      m_bordas.pegarBarra(event, *m_surface);
      return true;
    }
    m_entrada.pointerButton(x, y, event.button, event.pressed, event.serial, event.time, event.touch);
    break;
  }
  case PointerEvent::Type::Axis:
    m_entrada.pointerAxis(x, y, event.axis, event.axisSource, event.axisValue, event.axisDiscrete,
                          event.axisValue120, event.axisLines);
    break;
  }
  if (m_cena != nullptr && (m_cena->paintDirty() || m_cena->layoutDirty())) {
    if (m_cena->layoutDirty()) {
      m_surface->requestLayout();
    } else {
      m_surface->requestRedraw();
    }
  }
  return true;
}

void NorvaldAgendaJanela::onKeyboardEvent(const KeyboardEvent& event) {
  if (!aberta()) return;
  const bool ctrl = (event.modifiers & KeyMod::Ctrl) != 0;
  const bool alt = (event.modifiers & KeyMod::Alt) != 0;
  const bool shift = (event.modifiers & KeyMod::Shift) != 0;
  const InputArea* foco = m_entrada.focusedArea();
  // o Input não liga capturesAllKeys: quem diz que há campo com o foco é o cliente de texto
  const bool digitando = foco != nullptr && foco->textInputClient() != nullptr;
  const auto sym = event.sym;

  if (event.pressed && KeySymbol::isEscape(sym)) {
    // Esc fecha o que está por cima; sem nada por cima, a janela
    if (m_arrasto) {
      m_arrasto.reset();
      sujar(false, false, true, false);
    } else if (m_sobre != Sobre::Nada) {
      fecharSobre();
    } else if (digitando) {
      if (m_campoBusca != nullptr) m_campoBusca->setValue("");
      m_busca.clear();
      m_entrada.setFocus(nullptr);
      sujar(false, false, true, false);
    } else {
      fechar();
    }
    return;
  }
  if (event.pressed && ctrl && KeySymbol::isEnter(sym) && m_sobre == Sobre::Editor) {
    salvarEditor();
    return;
  }

  if (event.pressed && !digitando) {
    bool tratou = true;
    const auto letra = [&](std::uint32_t a, std::uint32_t b) { return !ctrl && !alt && (sym == a || sym == b); };
    if (ctrl && (sym == XKB_KEY_z || sym == XKB_KEY_Z)) {
      m_servico->desfazer();
    } else if (ctrl && (sym == XKB_KEY_w || sym == XKB_KEY_W)) {
      fechar();
      return;
    } else if (m_sobre == Sobre::Balao && (letra(XKB_KEY_e, XKB_KEY_E) || KeySymbol::isEnter(sym))) {
      if (m_evento.editavel) abrirEditor(m_evento, ag::rascunhoDe(m_evento));
    } else if (m_sobre == Sobre::Balao && (KeySymbol::isDelete(sym) || KeySymbol::isBackspace(sym))) {
      apagar(m_evento);
    } else if (sym == XKB_KEY_Tab || sym == XKB_KEY_ISO_Left_Tab) {
      if (m_sobre == Sobre::Nada || m_sobre == Sobre::Balao) focarProximoEvento(shift ? -1 : 1);
      else tratou = false;
    } else if (m_sobre == Sobre::Editor || m_sobre == Sobre::Pergunta) {
      tratou = false;
    } else if (letra(XKB_KEY_s, XKB_KEY_S)) {
      trocarVista(Vista::Semana);
    } else if (letra(XKB_KEY_d, XKB_KEY_D)) {
      trocarVista(Vista::Dia);
    } else if (letra(XKB_KEY_m, XKB_KEY_M)) {
      trocarVista(Vista::Mes);
    } else if (letra(XKB_KEY_p, XKB_KEY_P)) {
      trocarVista(Vista::Programacao);
    } else if (letra(XKB_KEY_h, XKB_KEY_H)) {
      m_rolarParaCedo = true;
      irParaDia(hoje(), false);
    } else if (letra(XKB_KEY_n, XKB_KEY_N)) {
      abrirCriar(m_ref, std::nullopt, Ancora{.x = 220 * escala(), .y = 60 * escala()});
    } else if (KeySymbol::isLeft(sym)) {
      andar(-1);
    } else if (KeySymbol::isRight(sym)) {
      andar(1);
    } else if (letra(XKB_KEY_slash, XKB_KEY_slash) && m_campoBusca != nullptr) {
      m_entrada.setFocus(m_campoBusca->inputArea());
    } else {
      tratou = false;
    }
    if (tratou) return;
  }
  m_entrada.keyEvent(event.sym, event.utf32, event.modifiers, event.pressed, event.preedit);
  if (m_cena != nullptr && (m_cena->paintDirty() || m_cena->layoutDirty())) {
    m_surface->requestLayout();
  }
}
