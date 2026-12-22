#include "shell/norvald/ilha_panel.h"

#include "calendar/calendar_service.h"
#include "dbus/mpris/mpris_art.h"
#include "compositors/compositor_platform.h"
#include "compositors/workspace_backend.h"
#include "notification/notification_manager.h"
#include "render/animation/motion_service.h"
#include "shell/lockscreen/lockscreen_chuva_node.h"
#include "shell/norvald/linha_hora.h"
#include "shell/norvald/espacos_panel.h"
#include "shell/norvald/ilha_controle.h"
#include "shell/norvald/ilha_dados.h"
#include "shell/norvald/ilha_medidas.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/repetir_faixa.h"
#include "shell/norvald/musica_site.h"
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

  constexpr float kRecuoDaChuva = 16.0F;

  void abrirMeio() {
    // openPanel troca o painel ativo: a ilha espiada fecha e o meio nasce no lugar
    PanelManager::instance().openPanel("meio", PanelOpenRequest{.output = norvald::IlhaControle::instancia().saida()});
  }

} // namespace

NorvaldIlhaPanel::NorvaldIlhaPanel(ControlCenterServices services) : m_svc(services), m_icones(services) {}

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
  const auto toca = m_svc.mpris != nullptr ? m_svc.mpris->activePlayer() : std::nullopt;
  d.tocando = norvald::assinaturaTocando(toca);
  if (const auto& site = norvald::MusicaSite::instancia().estado(); site && toca.has_value()) {
    d.tocando += "|" + site->repetir + "|" + site->titulo + "|" + std::to_string(static_cast<int>(site->duracao));
  }
  if (toca.has_value() && norvald::RepetirFaixa::instancia().ligado(toca->busName)) {
    d.tocando += "|repete";
  }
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
std::unique_ptr<Flex> NorvaldIlhaPanel::cabeca(const ilha::Gancho& g) {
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
                        .width = (ilha::kLargura - 2.0F * ilha::kMargem) * s,
                        .height = (ilha::kAlturaCabeca - 10.0F - ilha::kMargem) * s});
  linha->addChild(ui::label({.text = e::linhaDaHora(std::format("{:02}:{:02}", tm.tm_hour, tm.tm_min),
                                                    std::format("{}, {} de {}", kDiaCurto[tm.tm_wday], tm.tm_mday,
                                                                kMes[tm.tm_mon])),
                             .fontSize = e::tCorpo * s, .configure = [](Label& l) { l.setUseMarkup(true); }}));
  if (!clima.empty()) {
    linha->addChild(ui::box({.fill = e::linhaForte(), .width = 1.0F * s, .height = 14 * s}));
    linha->addChild(ui::label({.text = clima, .fontSize = e::tLegenda * s, .color = e::tinta2()}));
  }
  // 22/12 (ele: "o clique no volume, no wifi e no bluetooth"): cada ícone é um atalho; o resto da faixa abre o painel
  linha->addChild(ui::box({.fill = e::linhaForte(), .width = 1.0F * s, .height = 14 * s}));
  linha->addChild(m_icones.montar(s, g));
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
                                .onLeave = [g] { g.saiu(); },
                                .onClick = [](const InputArea::PointerData&) { abrirMeio(); }}));
  // gotas no vidro quando chove de verdade (ele: "gostei do choveu"); recuadas do canto, atrás do texto
  auto chuva = std::make_unique<lockscreen::LockscreenChuvaNode>();
  chuva->setParticipatesInLayout(false);
  chuva->setHitTestVisible(false);
  chuva->setVisible(false);
  chuva->setPosition(kRecuoDaChuva * s, 0.0F);
  chuva->setSize(larg - 2.0F * kRecuoDaChuva * s, alt);
  chuva->definirArea(larg - 2.0F * kRecuoDaChuva * s, alt);
  m_chuva = static_cast<lockscreen::LockscreenChuvaNode*>(raiz->addChild(std::move(chuva)));
  if (ilha::kCobreABarra) {
    // a faixa da hora é filha da área do clique: quem está na frente sem receber ponteiro (texto, chuva) engole o mouse,
    // e a ilha se fechava com ele parado na hora (22/12, visto antes de instalar)
    auto faixa = ui::inputArea({.width = larg - 2.0F * ilha::kMargem * s,
                                .height = (ilha::kAlturaCabeca - ilha::kMargem) * s, // inclui os 10 de respiro até os cartões
                                .onEnter = [g](const InputArea::PointerData&) { g.entrou(); },
                                .onLeave = [g] { g.saiu(); },
                                .onClick = [](const InputArea::PointerData&) { abrirMeio(); }});
    faixa->addChild(cabeca(g));
    raiz->addChild(std::move(faixa));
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
  m_tempo = {};
  m_cartoes->clearChildren();
  m_cartoes->addChild(ilha::cartaoProximo(d.proximo, d.fracaoDia, {s, larguras[0], altura}, g, [] { abrirMeio(); }));
  m_capa = {};
  if (const auto toca = m_svc.mpris != nullptr ? m_svc.mpris->activePlayer() : std::nullopt; toca.has_value()) {
    // capa de fora (streaming, YouTube): baixa uma vez, guarda, e o cartão se refaz quando chega
    m_capa.caminho = mpris::resolveArtworkSource(
        m_svc.httpClient, m_capasBaixando, mpris::effectiveArtUrl(*toca),
        [this] {
          m_suja = true;
          PanelManager::instance().refreshPanel("ilha");
        },
        m_vivo
    );
  }
  m_cartoes->addChild(ilha::cartaoTocando(m_svc.mpris, {s, larguras[1], altura}, g, m_capa, m_tempo));
  m_cartoes->addChild(ilha::cartaoAvisos(d.avisos, m_espaco, {s, larguras[2], altura}, g, [] { abrirMeio(); }));
}

void NorvaldIlhaPanel::onOpen(std::string_view /*context*/) {
  m_suja = true;
  ligarChuva();
  // o player, os avisos e os ícones mudam sem avisar o painel: 300 ms (o clique num ícone tem de responder), só enquanto aberta, e só redesenha se algo mudou
  m_relogio.startRepeating(std::chrono::milliseconds(300), [this] {
    if (m_icones.sincronizar()) {
      PanelManager::instance().requestLayout();
    }
    if (m_cartoes != nullptr && assinatura(lerDados()) != m_assinatura) {
      PanelManager::instance().refreshPanel("ilha");
    } else if (m_svc.mpris != nullptr && m_tempo.andar(*m_svc.mpris)) {
      PanelManager::instance().requestLayout();
    }
  });
}

void NorvaldIlhaPanel::ligarChuva() {
  const bool chove = m_svc.weather != nullptr && m_svc.weather->hasData()
      && norvald::codigoDeChuva(m_svc.weather->snapshot().current.weatherCode);
  if (m_chuva == nullptr || m_animations == nullptr || !chove || !MotionService::instance().enabled()) {
    return;
  }
  m_chuva->definirTinta(e::porModoCor(e::rgb(0xefe6d4), e::rgb(0x4a3a26)));
  m_chuva->preaquecer(6.0F);
  m_chuva->setVisible(true);
  m_chuvaPasso = std::chrono::steady_clock::now();
  // só existe com a ilha aberta: parada, a barra não gasta quadro nenhum
  m_animations->animateTimer(0.0F, 1.0F, 600000.0F, Easing::Linear, [this](float) {
    const auto agora = std::chrono::steady_clock::now();
    m_chuva->avancar(std::chrono::duration<float>(agora - m_chuvaPasso).count());
    m_chuvaPasso = agora;
  }, {}, m_chuva);
}

void NorvaldIlhaPanel::onClose() {
  m_relogio.stop();
  m_icones.soltar();
  m_chuva = nullptr;
  m_raiz = m_cartoes = nullptr;
  m_capa = {};
  m_tempo = {};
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
  m_icones.sincronizar();
  if (m_suja || assinatura(lerDados()) != m_assinatura) {
    refazerCartoes();
  }
  if (m_capa.imagem != nullptr && !m_capa.pronto && !m_capa.caminho.empty()) {
    m_capa.pronto = m_capa.imagem->setSourceFile(
        renderer, m_capa.caminho, {.targetSize = static_cast<int>(ilha::kCapa * contentScale()), .mipmap = true, .centerSquareCrop = true}
    );
  }
}
