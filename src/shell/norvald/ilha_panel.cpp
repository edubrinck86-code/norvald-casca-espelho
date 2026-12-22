#include "shell/norvald/ilha_panel.h"
#include "dbus/network/inetwork_service.h"
#include "dbus/upower/upower_service.h"
#include "pipewire/pipewire_service.h"

#include "calendar/calendar_service.h"
#include "compositors/compositor_platform.h"
#include "compositors/workspace_backend.h"
#include "notification/notification_manager.h"
#include "shell/norvald/espacos_panel.h"
#include "shell/norvald/ilha_controle.h"
#include "shell/norvald/ilha_dados.h"
#include "shell/norvald/ilha_medidas.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/tocando_agora.h"
#include "shell/panel/panel_manager.h"
#include "system/weather_service.h"
#include "ui/builders.h"
#include "ui/controls/image.h"

#include <array>
#include <chrono>
#include <ctime>
#include <format>

namespace e = norvald::estilo;
namespace ilha = norvald::ilha;

namespace {

  constexpr std::array<const char*, 7> kDiaCurto = {"dom.", "seg.", "ter.", "qua.", "qui.", "sex.", "sáb."};
  constexpr std::array<const char*, 12> kMes = {"jan.", "fev.", "mar.", "abr.", "mai.", "jun.",
                                                "jul.", "ago.", "set.", "out.", "nov.", "dez."};

  void abrirMeio() {
    // openPanel troca o painel ativo: a ilha espiada fecha e o meio nasce no lugar
    PanelManager::instance().openPanel("meio", PanelOpenRequest{.output = norvald::IlhaControle::instancia().saida()});
  }

} // namespace

NorvaldIlhaPanel::NorvaldIlhaPanel(ControlCenterServices services) : m_svc(services) {}

NorvaldIlhaPanel::~NorvaldIlhaPanel() = default;

float NorvaldIlhaPanel::preferredWidth() const { return scaled(ilha::kLargura); }

float NorvaldIlhaPanel::preferredHeight() const { return scaled(ilha::alturaDoPainel(ilha::kCobreABarra)); }

std::string NorvaldIlhaPanel::espacoAtivo() const {
  if (m_svc.platform == nullptr) {
    return {};
  }
  for (const auto& w : norvald::espacosEmUso(m_svc.platform)) {
    if (w.active) {
      return norvald::nomeDoEspaco(w);
    }
  }
  return {};
}

NorvaldIlhaPanel::Dados NorvaldIlhaPanel::lerDados() const {
  Dados d;
  const auto agora = std::chrono::system_clock::now();
  if (m_svc.calendar != nullptr && m_svc.calendar->hasData()) {
    d.proximo = norvald::proximoCompromisso(m_svc.calendar->snapshot().events, agora);
  }
  d.fracaoDia = norvald::fracaoDoDia(agora);
  d.tocando = norvald::assinaturaTocando(m_svc.mpris != nullptr ? m_svc.mpris->activePlayer() : std::nullopt);
  int novos = 0;
  std::string ultimo;
  if (m_svc.notifications != nullptr) {
    const auto& historico = m_svc.notifications->history();
    for (const auto& h : historico) {
      novos += h.seen ? 0 : 1;
    }
    if (!historico.empty()) {
      const auto& n = historico.back().notification;
      ultimo = !n.summary.empty() ? n.summary : n.body;
    }
  }
  d.avisos = norvald::resumoAvisos(novos, ultimo);
  return d;
}

// Sem a fração do dia: ela anda sozinha e redesenhar por ela a cada segundo é o que a régua dele proíbe.
// O minuto já entra por `quando` ("daqui a 11 h" muda de hora em hora).
std::string NorvaldIlhaPanel::assinatura(const Dados& d) {
  return std::format("{}|{}|{}|{}|{}|{}", d.proximo.hora, d.proximo.titulo, d.proximo.quando, d.tocando,
                     d.avisos.numero, d.avisos.ultimo);
}

// A faixa da hora no alto (só com kCobreABarra): hora em Caslon · data · clima, no lugar exato da pílula compacta.
std::unique_ptr<Flex> NorvaldIlhaPanel::cabeca() const {
  const float s = contentScale();
  const std::time_t t = std::time(nullptr);
  std::tm tm{};
  localtime_r(&t, &tm);
  std::string clima;
  if (m_svc.weather != nullptr && m_svc.weather->hasData()) {
    const auto& w = m_svc.weather->snapshot();
    clima = std::format("{:.0f}°", m_svc.weather->displayTemperature(w.current.temperatureC));
  }
  // a mesma linha da pílula compacta (clock_widget): hora Caslon 600 · data em itálico | clima, no mesmo lugar
  auto linha = ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center, .gap = e::rGrupo * s,
                        .height = (ilha::kAlturaCabeca - 10.0F - ilha::kMargem) * s});
  linha->addChild(ui::label({.text = std::format("<span font_family=\"Libre Caslon Text\" weight=\"600\" "
                                                 "foreground=\"#ece3d3\">{:02}:{:02}</span><span foreground=\"#a69c89\">"
                                                 "  \xC2\xB7  </span><span font_family=\"Libre Caslon Text\" "
                                                 "style=\"italic\" foreground=\"#c3b8a6\">{}, {} de {}</span>",
                                                 tm.tm_hour, tm.tm_min, kDiaCurto[tm.tm_wday], tm.tm_mday,
                                                 kMes[tm.tm_mon]),
                             .fontSize = e::tCorpo * s, .configure = [](Label& l) { l.setUseMarkup(true); }}));
  if (!clima.empty()) {
    linha->addChild(ui::box({.fill = e::linhaForte(), .width = 1.0F * s, .height = 14 * s}));
    linha->addChild(ui::label({.text = clima, .fontSize = e::tLegenda * s, .color = e::tinta2()}));
  }
  // 22/12 (ele: "a ilha sozinha", ícones só de leitura): Wi-Fi, som e bateria na ponta, sem clique próprio;
  // o clique é da ilha inteira e abre o painel no Dia (Sistema fica numa aba lá dentro)
  linha->addChild(ui::box({.fill = e::linhaForte(), .width = 1.0F * s, .height = 14 * s}));
  const auto icone = [&](std::string g) {
    linha->addChild(ui::glyph({.glyph = std::move(g), .glyphSize = e::iTexto * s, .color = e::tinta2()}));
  };
  if (m_svc.network != nullptr) {
    const auto& r = m_svc.network->state();
    icone(r.wirelessEnabled && r.connected ? "wifi" : "wifi-off");
  }
  if (m_svc.audio != nullptr) {
    const AudioNode* saida = m_svc.audio->defaultSink();
    icone(saida != nullptr && saida->muted ? "volume-off" : "volume");
  }
  if (m_svc.upower != nullptr && m_svc.upower->state().isPresent) {
    icone("battery-4");
  }
  return linha;
}

void NorvaldIlhaPanel::create() {
  const float s = contentScale();
  auto raiz = ui::column({.out = &m_raiz, .align = FlexAlign::Stretch, .padding = ilha::kMargem * s,
                          .fill = e::vidro(), .radius = e::raioPainelEspiado * s,
                          .border = e::aro(), .borderWidth = 1.0F}); // aro de cobre (22/12)
  const norvald::ilha::Gancho g{.entrou = [] { norvald::IlhaControle::instancia().painelEntrou(); },
                                .saiu = [] { norvald::IlhaControle::instancia().painelSaiu(); }};
  const float larg = ilha::kLargura * s;
  const float alt = ilha::alturaDoPainel(ilha::kCobreABarra) * s;
  // fundo e margens do painel: a área que cobre o que os cartões não cobrem (ponteiro no vão não pode contar como fora)
  raiz->addChild(ui::inputArea({.x = 0.0F, .y = 0.0F, .width = larg, .height = alt, .participatesInLayout = false,
                                .onEnter = [g](const InputArea::PointerData&) { g.entrou(); },
                                .onLeave = [g] { g.saiu(); }}));
  if (ilha::kCobreABarra) {
    // clicar na faixa da hora faz o que o clique na pílula fazia: abre o painel do meio
    raiz->addChild(cabeca());
    raiz->addChild(ui::row({.height = 10.0F * s})); // respiro entre a hora e os cartões (22/12, ele)
    raiz->addChild(ui::inputArea({.x = 0.0F, .y = 0.0F, .width = larg, .height = ilha::kAlturaCabeca * s,
                                  .participatesInLayout = false,
                                  .onEnter = [g](const InputArea::PointerData&) { g.entrou(); },
                                  .onLeave = [g] { g.saiu(); },
                                  .onClick = [](const InputArea::PointerData&) { abrirMeio(); }}));
  }
  raiz->addChild(ui::row({.out = &m_cartoes, .align = FlexAlign::Stretch, .gap = ilha::kVao * s}));
  setRoot(std::move(raiz));
  m_suja = true;
}

void NorvaldIlhaPanel::refazerCartoes() {
  m_suja = false;
  if (m_cartoes == nullptr) {
    return;
  }
  const float s = contentScale();
  const Dados d = lerDados();
  m_assinatura = assinatura(d);
  m_espaco = espacoAtivo();
  const auto larguras = ilha::largurasDosCartoes();
  const float altura = ilha::alturaDosCartoes(ilha::kCobreABarra);
  const norvald::ilha::Gancho g{.entrou = [] { norvald::IlhaControle::instancia().painelEntrou(); },
                                .saiu = [] { norvald::IlhaControle::instancia().painelSaiu(); }};
  m_cartoes->clearChildren();
  m_cartoes->addChild(ilha::cartaoProximo(d.proximo, d.fracaoDia, {s, larguras[0], altura}, g, [] { abrirMeio(); }));
  m_cartoes->addChild(ilha::cartaoTocando(m_svc.mpris, {s, larguras[1], altura}, g, m_capa));
  m_cartoes->addChild(ilha::cartaoAvisos(d.avisos, m_espaco, {s, larguras[2], altura}, g, [] { abrirMeio(); }));
}

void NorvaldIlhaPanel::onOpen(std::string_view /*context*/) {
  m_suja = true;
  // o player e os avisos mudam sem avisar o painel: 1 s, só enquanto aberta, e só redesenha se algo mudou
  m_relogio.startRepeating(std::chrono::milliseconds(1000), [this] {
    if (m_cartoes != nullptr && assinatura(lerDados()) != m_assinatura) {
      PanelManager::instance().refreshPanel("ilha");
    }
  });
}

void NorvaldIlhaPanel::onClose() {
  m_relogio.stop();
  m_raiz = m_cartoes = nullptr;
  m_capa = {};
  m_assinatura.clear();
  clearReleasedRoot();
  norvald::IlhaControle::instancia().painelEspiadoFechou();
}

void NorvaldIlhaPanel::doLayout(Renderer& renderer, float width, float height) {
  if (m_raiz == nullptr) {
    return;
  }
  m_raiz->setSize(width, height);
  m_raiz->layout(renderer);
}

void NorvaldIlhaPanel::doUpdate(Renderer& renderer) {
  if (m_raiz == nullptr) {
    return;
  }
  if (m_suja || assinatura(lerDados()) != m_assinatura) {
    refazerCartoes();
  }
  if (m_capa.imagem != nullptr && !m_capa.pronto && !m_capa.caminho.empty()) {
    m_capa.pronto = m_capa.imagem->setSourceFile(
        renderer, m_capa.caminho, {.targetSize = static_cast<int>(40 * contentScale()), .mipmap = true}
    );
  }
}
