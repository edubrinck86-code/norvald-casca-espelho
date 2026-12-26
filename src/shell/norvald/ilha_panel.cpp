#include "shell/norvald/ilha_panel.h"

#include "calendar/calendar_service.h"
#include "core/deferred_call.h"
#include "core/log.h"
#include "dbus/mpris/mpris_art.h"
#include "compositors/compositor_platform.h"
#include "notification/notification_manager.h"
#include "render/animation/motion_service.h"
#include "shell/lockscreen/lockscreen_chuva_node.h"
#include "shell/norvald/efeito_curvas.h"
#include "shell/norvald/estado_secretaria.h"
#include "shell/norvald/ilha_controle.h"
#include "shell/norvald/ilha_dados.h"
#include "shell/norvald/ilha_medidas.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/pomodoro.h"
#include "shell/norvald/relevo.h"
#include "shell/norvald/repetir_faixa.h"
#include "shell/norvald/rodar_app.h"
#include "shell/norvald/musica_site.h"
#include "shell/norvald/tocando_agora.h"
#include "shell/panel/panel_manager.h"
#include "system/weather_service.h"
#include "ui/builders.h"
#include "ui/controls/box.h"
#include "ui/controls/image.h"
#include "render/scene/input_area.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>

namespace e = norvald::estilo;
namespace ilha = norvald::ilha;

namespace {

  constexpr Logger kLog("ilha");

  constexpr float kRecuoDaChuva = 16.0F;
  constexpr float kBolinha = 6.0F;
  constexpr float kBolinhaLonga = 16.0F;
  constexpr float kAlvoBolinha = 14.0F;
  constexpr float kRodape = 16.0F; // das bolinhas até a beira de baixo

  void abrirMeio() {
    // openPanel troca o painel ativo: a ilha espiada fecha e o meio nasce no lugar
    PanelManager::instance().openPanel("meio", PanelOpenRequest{.output = norvald::IlhaControle::instancia().saida()});
  }

} // namespace

NorvaldIlhaPanel::NorvaldIlhaPanel(ControlCenterServices services) : m_svc(services) {}

NorvaldIlhaPanel::~NorvaldIlhaPanel() = default;

float NorvaldIlhaPanel::preferredWidth() const { return scaled(ilha::kMaior.largura); }

float NorvaldIlhaPanel::preferredHeight() const { return scaled(ilha::kMaior.altura); }

std::optional<std::pair<float, float>> NorvaldIlhaPanel::tamanhoDoCorpo() const {
  const float s = contentScale();
  return std::pair{m_tamanho.largura * s, m_tamanho.altura * s};
}

NorvaldIlhaPanel::Dados NorvaldIlhaPanel::lerDados() const {
  Dados d;
  const auto agora = std::chrono::system_clock::now();
  if (m_svc.calendar != nullptr && m_svc.calendar->hasData()) {
    d.proximo = norvald::fichaProximo(m_svc.calendar->snapshot().events, agora);
  }
  const auto toca = m_svc.mpris != nullptr ? m_svc.mpris->activePlayer() : std::nullopt;
  d.tocando = norvald::assinaturaTocando(toca);
  if (const auto& site = norvald::MusicaSite::instancia().estado(); site && toca.has_value()) {
    d.tocando += "|" + site->repetir + "|" + site->titulo + "|" + std::to_string(static_cast<int>(site->duracao));
  }
  if (toca.has_value() && norvald::RepetirFaixa::instancia().ligado(toca->busName)) {
    d.tocando += "|repete";
  }
  d.ela = norvald::EstadoSecretaria::instancia().atual();
  d.foco = Pomodoro::instancia().rodando() ? std::max<std::int64_t>(1, Pomodoro::instancia().minutosRestantes()) : 0;
  if (m_svc.notifications != nullptr) {
    for (const auto& h : m_svc.notifications->history()) {
      if (h.seen) {
        continue;
      }
      d.aviso = &h.notification;
      d.tom = std::max(d.tom, norvald::tomDoAviso(h.notification));
    }
  }
  return d;
}

std::string NorvaldIlhaPanel::assinatura(const Dados& d) {
  return std::format("{}|{}{}|{}|{}|{}{}{}|{}|{}|{}|{}", d.proximo.titulo, d.proximo.numero, d.proximo.unidade, d.proximo.depois,
                     d.tocando, static_cast<int>(d.ela.estado), d.ela.titulo, d.ela.detalhe, d.foco, d.aviso != nullptr ? d.aviso->id : 0U,
                     d.aviso != nullptr ? d.aviso->summary + d.aviso->body : std::string{}, static_cast<int>(d.tom));
}

void NorvaldIlhaPanel::create() {
  const float s = contentScale();
  const float larg = ilha::kMaior.largura * s;
  const float alt = ilha::kMaior.altura * s;
  auto raiz = ui::column({.out = &m_raiz});
  m_corpo = static_cast<Box*>(raiz->addChild(norvald::relevo::corpo(e::raioPainelEspiado * s)));
  // gotas no vidro quando chove de verdade (ele: "gostei do choveu"); recuadas do canto, atrás do texto
  auto chuva = std::make_unique<lockscreen::LockscreenChuvaNode>();
  chuva->setParticipatesInLayout(false);
  chuva->setHitTestVisible(false);
  chuva->setVisible(false);
  chuva->setPosition(kRecuoDaChuva * s, 0.0F);
  chuva->setSize(larg - 2.0F * kRecuoDaChuva * s, alt);
  chuva->definirArea(larg - 2.0F * kRecuoDaChuva * s, alt);
  m_chuva = static_cast<lockscreen::LockscreenChuvaNode*>(raiz->addChild(std::move(chuva)));
  // a área vale para a superfície toda, não só para o corpo: passar de uma página grande para uma pequena deixaria o
  // mouse do lado de fora e a ilha se fecharia no meio do gesto
  raiz->addChild(ui::inputArea(
      {.out = &m_area, .x = 0.0F, .y = 0.0F, .width = larg, .height = alt, .participatesInLayout = false,
       .onEnter = [](const InputArea::PointerData&) { norvald::IlhaControle::instancia().painelEntrou(); },
       .onLeave = [] { norvald::IlhaControle::instancia().painelSaiu(); },
       .onClick =
           [this](const InputArea::PointerData& d) {
             const float s2 = contentScale();
             const bool fora = std::abs(d.localX - ilha::kMaior.largura * 0.5F * s2) > m_tamanho.largura * 0.5F * s2
                 || d.localY > m_tamanho.altura * s2;
             DeferredCall::callLater([fora] { fora ? PanelManager::instance().closePanelById("ilha") : abrirMeio(); });
           },
       .onAxisHandler =
           [this](const InputArea::PointerData& d) {
             const float passo = d.scrollSteps();
             if (passo != 0.0F && !ilha::rodaVale(std::chrono::duration_cast<std::chrono::milliseconds>(
                     std::chrono::steady_clock::now() - m_apertou).count())) {
               kLog.debug("roda junto do clique: a página fica");
               return true;
             }
             if (passo != 0.0F && d.scrollStepStartsGesture()) { // uma página por gesto, por mais que o dedo ande
               if (passo > 0.0F && m_indice + 1 < m_folhas.size()) {
                 irPara(m_indice + 1);
               } else if (passo < 0.0F && m_indice > 0) {
                 irPara(m_indice - 1);
               }
             }
             return true;
           }}));
  setRoot(std::move(raiz));
  m_folhas.clear();
  m_bolinhas = nullptr;
  m_suja = true;
}

void NorvaldIlhaPanel::agirNoAviso(std::uint32_t id, const std::string& chave) {
  if (m_svc.notifications == nullptr) {
    return;
  }
  // a autorização de subir a janela sai na hora do clique
  const std::string senha = m_svc.platform != nullptr
      ? m_svc.platform->requestActivationToken(m_svc.platform->lastPointerSurface()) : std::string{};
  if (chave == "default") {
    (void)m_svc.notifications->clicar(id, senha);
  } else {
    (void)m_svc.notifications->invokeAction(id, chave, senha, true);
  }
  PanelManager::instance().closePanelById("ilha");
}

void NorvaldIlhaPanel::refazerPaginas() {
  m_suja = false;
  if (m_area == nullptr) {
    return;
  }
  const float s = contentScale();
  const Dados d = lerDados();
  m_assinatura = assinatura(d);
  m_corpo->setBackgroundFinish(norvald::relevo::brilho(d.tom, d.aviso != nullptr, 13.0F * s));
  const ilha::Gancho g{.entrou = [] { norvald::IlhaControle::instancia().painelEntrou(); },
                       .saiu = [] { norvald::IlhaControle::instancia().painelSaiu(); },
                       .apertou = [this] { m_apertou = std::chrono::steady_clock::now(); }};
  // refazer não tira ninguém da página em que está
  const std::optional<ilha::Pagina> antes = m_folhas.empty() ? std::nullopt : std::optional{m_folhas[m_indice].qual};
  m_animations->cancelForOwner(m_area);
  m_tempo = {};
  m_capa = {};
  m_folhas.clear();
  while (!m_area->children().empty()) {
    (void)m_area->removeChild(m_area->children().back().get());
  }
  m_bolinhas = nullptr;
  const auto por = [&](ilha::Pagina qual, ilha::Tamanho tamanho, std::unique_ptr<InputArea> pagina) {
    m_folhas.push_back({qual, tamanho, static_cast<InputArea*>(m_area->addChild(std::move(pagina)))});
  };

  if (d.ela.estado != norvald::EstadoDela::Parada) {
    por(ilha::Pagina::Secretaria, ilha::tamanhoDaPagina(ilha::Pagina::Secretaria), ilha::paginaSecretaria(d.ela, s, g, [this] {
          (void)norvald::rodarApp({"norvald-secretaria"}, m_svc.platform);
          PanelManager::instance().closePanelById("ilha");
        }));
  }
  if (d.aviso != nullptr) {
    const std::uint32_t id = d.aviso->id;
    ilha::Acoes acoes;
    if (m_svc.notifications->responde(id)) {
      for (std::size_t i = 0; i + 1 < d.aviso->actions.size() && i < kMaxNotificationActions; i += 2) {
        if (d.aviso->actions[i] != "default" && d.aviso->actions[i] != "inline-reply") {
          acoes.emplace_back(d.aviso->actions[i], d.aviso->actions[i + 1]);
        }
      }
    }
    const bool leva = m_svc.notifications->clicavel(id);
    por(ilha::Pagina::Aviso, ilha::tamanhoDaPagina(ilha::Pagina::Aviso, !acoes.empty()),
        ilha::paginaAviso(*d.aviso, acoes, s, g, [this, id, leva] { leva ? agirNoAviso(id, "default") : abrirMeio(); },
                          [this, id](const std::string& chave) { agirNoAviso(id, chave); }));
  }
  if (const auto toca = m_svc.mpris != nullptr ? m_svc.mpris->activePlayer() : std::nullopt; toca.has_value()) {
    // capa de fora (streaming, YouTube): baixa uma vez, guarda, e a página se refaz quando chega
    m_capa.caminho = mpris::resolveArtworkSource(
        m_svc.httpClient, m_capasBaixando, mpris::effectiveArtUrl(*toca),
        [this] {
          m_suja = true;
          PanelManager::instance().refreshPanel("ilha");
        },
        m_vivo
    );
    por(ilha::Pagina::Tocando, ilha::tamanhoDaPagina(ilha::Pagina::Tocando),
        ilha::paginaTocando(*m_svc.mpris, s, g, m_capa, m_tempo, [] { abrirMeio(); }));
  }
  if (d.proximo.ha || (m_folhas.empty() && d.foco == 0)) {
    const auto ficha = d.proximo.ha ? d.proximo
                                    : norvald::FichaProximo{.titulo = "Nada marcado", .numero = "0", .unidade = "avisos",
                                                            .horario = "Sem compromissos por vir"};
    por(ilha::Pagina::Proximo, ilha::tamanhoDaPagina(ilha::Pagina::Proximo),
        ilha::paginaProximo(ficha, s, g, [] { abrirMeio(); }));
  }
  if (d.foco > 0) {
    por(ilha::Pagina::Foco, ilha::tamanhoDaPagina(ilha::Pagina::Foco),
        ilha::paginaFoco(Pomodoro::instancia(), s, g, [] { abrirMeio(); }, [] { Pomodoro::instancia().parar(); }));
  }

  const auto vez = [&](const Folha& f) { return ilha::vezDeAbrir(f.qual, d.ela.chama()); };
  auto onde = std::ranges::find_if(m_folhas, [&](const Folha& f) { return antes == f.qual; });
  if (onde == m_folhas.end()) {
    onde = std::ranges::min_element(m_folhas, {}, vez);
  }
  m_indice = static_cast<std::size_t>(onde - m_folhas.begin());
  m_posicao = static_cast<float>(m_indice);
  m_tamanho = m_folhas[m_indice].tamanho;
  refazerBolinhas();
  posicionar();
}

void NorvaldIlhaPanel::refazerBolinhas() {
  const float s = contentScale();
  auto linha = ui::row({.out = &m_bolinhas, .align = FlexAlign::Center, .participatesInLayout = false});
  if (m_folhas.size() > 1) {
    for (std::size_t i = 0; i < m_folhas.size(); ++i) {
      auto alvo = ui::inputArea({.width = (kBolinhaLonga + kBolinha) * s, .height = kAlvoBolinha * s,
                                 .onEnter = [](const InputArea::PointerData&) { norvald::IlhaControle::instancia().painelEntrou(); },
                                 .onLeave = [] { norvald::IlhaControle::instancia().painelSaiu(); },
                                 .onClick = [this, i](const InputArea::PointerData&) { irPara(i); }});
      alvo->addChild(ui::row({.out = &m_folhas[i].bolinha, .radius = kBolinha * 0.5F * s, .height = kBolinha * s}));
      linha->addChild(std::move(alvo));
    }
  }
  m_area->addChild(std::move(linha));
}

void NorvaldIlhaPanel::irPara(std::size_t indice) {
  if (indice >= m_folhas.size() || indice == m_indice || m_animations == nullptr) {
    return;
  }
  kLog.debug("página {} -> {}", m_indice, indice);
  m_indice = indice;
  const float de = m_posicao;
  const auto tamanho = m_tamanho;
  m_animations->cancelForOwner(m_area);
  m_animations->animate(0.0F, 1.0F, norvald::efeito::kMolaIlhaMs, Easing::Linear, [this, de, tamanho](float t) {
    const float p = norvald::efeito::molaDaIlha(t, zetaDaMola());
    m_posicao = de + (static_cast<float>(m_indice) - de) * p;
    m_tamanho = ilha::entre(tamanho, m_folhas[m_indice].tamanho, p);
    posicionar();
    PanelManager::instance().refazerCorpo();
  }, {}, m_area);
  PanelManager::instance().requestRedraw();
}

// só a página da vez recebe o ponteiro; a que saiu fica invisível e não gasta desenho
void NorvaldIlhaPanel::posicionar() {
  const float s = contentScale();
  const float meio = ilha::kMaior.largura * 0.5F;
  for (std::size_t i = 0; i < m_folhas.size(); ++i) {
    auto& f = m_folhas[i];
    const float longe = static_cast<float>(i) - m_posicao;
    const float opaca = ilha::opacidadeDaPagina(longe);
    f.area->setPosition((meio - f.tamanho.largura * 0.5F + longe * ilha::kPassoPagina) * s, ilha::kTopoPagina * s);
    f.area->setOpacity(opaca);
    f.area->setHitTestVisible(i == m_indice);
    if (f.bolinha != nullptr) {
      const float viva = std::clamp(1.0F - std::abs(longe), 0.0F, 1.0F);
      const float w = kBolinha + (kBolinhaLonga - kBolinha) * viva;
      f.bolinha->setSize(w * s, kBolinha * s);
      f.bolinha->setPosition((kBolinhaLonga + kBolinha - w) * 0.5F * s, (kAlvoBolinha - kBolinha) * 0.5F * s);
      f.bolinha->setFill(i == m_indice ? e::cobre() : e::linhaForte());
    }
  }
  if (m_bolinhas != nullptr) {
    const float w = static_cast<float>(m_folhas.size()) * (kBolinhaLonga + kBolinha);
    m_bolinhas->setPosition((meio - w * 0.5F) * s, (m_tamanho.altura - kRodape) * s);
  }
}

void NorvaldIlhaPanel::onOpen(std::string_view /*context*/) {
  m_suja = true;
  ligarChuva();
  // o player e os avisos mudam sem avisar o painel: 300 ms, só enquanto aberta, e só redesenha se algo mudou
  m_relogio.startRepeating(std::chrono::milliseconds(300), [this] {
    if (m_area != nullptr && assinatura(lerDados()) != m_assinatura) {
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
  m_chuva = nullptr;
  m_raiz = m_bolinhas = nullptr;
  m_area = nullptr;
  m_folhas.clear();
  m_indice = 0;
  m_corpo = nullptr;
  m_capa = {};
  m_tempo = {};
  m_assinatura.clear();
  clearReleasedRoot();
  norvald::IlhaControle::instancia().painelEspiadoFechou();
}

void NorvaldIlhaPanel::corpoDaMola(float x, float largura, float altura) {
  if (m_corpo != nullptr) {
    m_corpo->setPosition(x, 0.0F);
    m_corpo->setSize(largura, altura);
  }
}

void NorvaldIlhaPanel::doLayout(Renderer& renderer, float width, float height) {
  if (m_raiz == nullptr) {
    return;
  }
  m_raiz->setSize(width, height);
  m_raiz->layout(renderer);
  if (m_area != nullptr) {
    m_area->layout(renderer); // fora do fluxo da raiz
    if (m_bolinhas != nullptr) m_bolinhas->layout(renderer);
    posicionar();
  }
}

void NorvaldIlhaPanel::doUpdate(Renderer& renderer) {
  if (m_raiz == nullptr) {
    return;
  }
  if (m_suja || assinatura(lerDados()) != m_assinatura) {
    refazerPaginas();
  }
  if (m_capa.imagem != nullptr && !m_capa.pronto && !m_capa.caminho.empty()) {
    m_capa.pronto = m_capa.imagem->setSourceFile(
        renderer, m_capa.caminho, {.targetSize = static_cast<int>(ilha::kCapa * contentScale()), .mipmap = true, .centerSquareCrop = true}
    );
  }
}
