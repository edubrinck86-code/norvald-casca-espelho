#include "shell/norvald/meio_panel.h"

#include "calendar/calendar_service.h"
#include "config/config_service.h"
#include "core/deferred_call.h"
#include "net/url_open.h"
#include "notification/notification_manager.h"
#include "shell/norvald/acabamento.h"
#include "shell/norvald/efeito_curvas.h"
#include "shell/norvald/nivel_do_aviso.h"
#include "shell/norvald/agenda_abrir.h"
#include "shell/norvald/ilha_dados.h"
#include "shell/norvald/esqueleto.h"
#include "shell/norvald/google_tarefas.h"
#include "shell/norvald/tarefas_janela.h"
#include "shell/norvald/padroes.h"
#include "shell/norvald/notas_recentes.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/panel/panel_manager.h"
#include "system/weather_service.h"
#include "compositors/compositor_platform.h"
#include "compositors/workspace_backend.h"
#include "shell/norvald/aro_espaco.h"
#include "shell/norvald/espacos_nomes.h"
#include "shell/norvald/espacos_panel.h"
#include "shell/norvald/relevo.h"
#include "render/animation/animation_manager.h"
#include "ui/controls/box.h"
#include "ui/controls/label.h"
#include "shell/norvald/clima_ficha.h"
#include "shell/norvald/espacos_faixa.h"
#include "shell/norvald/aviso_janela.h"
#include "shell/norvald/ilha_controle.h"
#include "shell/norvald/rapido_panel.h"
#include "ui/controls/image.h"
#include "shell/norvald/norvald_paletas.h"
#include "ui/builders.h"
#include "system/process.h"
#include "ui/controls/scroll_view.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <ctime>
#include <format>
#include <map>
#include <vector>

namespace e = norvald::estilo;

namespace {

  // medidas do #meio: 1120 de largura, colunas 1fr 1fr 300 px, .col com padding 14/16
  constexpr float kLargura = 1120.0F;
  constexpr float kRespiroFaixa = 8.0F; // em cima e embaixo da linha dos espaços
  constexpr float kAlturaAbas = 44.0F;  // Dia | Sistema
  constexpr float kMargem = 12.0F;      // da bandeja até as peças
  constexpr float kLarguraHoje = 300.0F;
  constexpr float kPocoHoje = 104.0F;   // o dia, acima dos avisos; vazio, uma linha basta
  constexpr float kPocoHojeVazio = 40.0F;
  constexpr std::size_t kNotas = 3;
  constexpr float kAlturaDia = 34.0F;   // o círculo do dia; a casa cresce com a coluna
  constexpr float kAltura = 700.0F;     // abas e espaços na mesma linha + colunas (o resto)
  constexpr float kAlturaMinima = 520.0F;
  constexpr float kReservaTopo = 56.0F; // ilha e o vão até o painel
  constexpr float kReservaDock = 92.0F; // dock (83) e um vão
  constexpr float kLarguraAgenda = 312.0F;
  constexpr float kCaixa = 22.0F; // caixa de concluir a tarefa
  constexpr float kFolgaSistema = 6.0F;
  constexpr float kLarguraSistema = norvald::estilo::larguraRapido + 2.0F * (kFolgaSistema + kMargem);
  constexpr float kPadV = 14.0F;
  constexpr float kPadH = 16.0F;

  constexpr std::array<const char*, 7> kDia = {"domingo", "segunda", "terça", "quarta", "quinta", "sexta", "sábado"};
  constexpr std::array<const char*, 12> kMes = {"janeiro", "fevereiro", "março",    "abril",   "maio",     "junho",
                                                "julho",   "agosto",    "setembro", "outubro", "novembro", "dezembro"};

  // 22/12/2026: estado vazio com glifo apagado (24 px, tinta3) acima do texto, centralizado; era só uma linha solta
  std::unique_ptr<Flex> vazioComGlifo(const char* glifo, const std::string& texto, float s) {
    return ui::column({.align = FlexAlign::Center, .gap = e::rGrupo * s, .padding = e::rCartao * s},
                      ui::glyph({.glyph = glifo, .glyphSize = e::iDestaque * s, .color = e::tinta3()}),
                      ui::label({.text = texto, .fontSize = e::tCorpo * s, .color = e::tinta3()}));
  }

  // a rolagem vai até a beira da coluna: o cartão se alinha com o título e a sombra e o brilho não são cortados
  std::unique_ptr<Flex> recuado(std::unique_ptr<Node> no, float s) {
    auto r = ui::column({.align = FlexAlign::Stretch, .paddingH = kPadH * s});
    r->addChild(std::move(no));
    return r;
  }

  void fixarAltura(Flex& f, float altura) {
    f.setMinHeight(altura);
    f.setMaxHeight(altura);
  }

  void margemDaLista(ScrollView& rola, float s) {
    rola.setReserveScrollbarGutter(true);
    rola.content()->setPadding(e::rGrupo * s, std::max(0.0F, kPadH * s - rola.scrollbarGutter()), e::e3 * s, kPadH * s);
  }

  std::tm local(std::time_t t) {
    std::tm out{};
    localtime_r(&t, &out);
    return out;
  }

  std::tm agora() { return local(std::time(nullptr)); }

  std::string hojeIso() {
    const std::tm h = agora();
    return std::format("{:04}-{:02}-{:02}", h.tm_year + 1900, h.tm_mon + 1, h.tm_mday);
  }

  std::string ddmm(const std::string& iso) { return iso.size() >= 10 ? iso.substr(8, 2) + "/" + iso.substr(5, 2) : iso; }

  // ações de botões das listas rodam depois do clique: a lista é refeita e o botão deixa de existir
  void depois(std::function<void()> acao) { DeferredCall::callLater(std::move(acao)); }

  void pedirRedesenho() { PanelManager::instance().refreshPanel("meio"); }

  // .lk: link discreto (12 px, tinta3, clareia no hover)
  Button::ButtonPalette paletaLink() {
    Button::ButtonPalette p;
    p.normal = {.bg = e::transparente(), .border = e::transparente(), .label = e::tinta3()};
    p.hover = {.bg = e::transparente(), .border = e::transparente(), .label = e::tinta()};
    p.pressed = p.hover;
    p.disabled = p.normal;
    return p;
  }

  std::unique_ptr<Button> link(const std::string& texto, float s, std::function<void()> aoClicar) {
    return ui::button({.text = texto, .fontSize = e::tLegenda * s, .customPalette = paletaLink(), .padding = 2 * s,
                       .onClick = std::move(aoClicar)});
  }

  // .btn (12 px, raio 9, padding 6/10); o primeiro da notificação é .btn.pri
  std::unique_ptr<Button> botaoPequeno(const std::string& texto, bool principal, float s, std::function<void()> f) {
    return ui::button({.text = texto, .fontSize = e::tLegenda * s, .paddingV = e::rGrupo * s, .paddingH = e::e3 * s, .radius = 9 * s, .onClick = std::move(f),
                       .configure = [principal](Button& b) { norvald::relevo::tecla(b, principal, 0.7F); }});
  }

  std::string quando(const Notification& n) {
    using namespace std::chrono;
    const auto recebido = n.receivedWallClock.value_or(system_clock::now());
    const auto min = duration_cast<minutes>(system_clock::now() - recebido).count();
    if (min < 1) {
      return "agora";
    }
    if (min < 60) {
      return std::format("{} min", min);
    }
    const std::tm t = local(system_clock::to_time_t(recebido));
    return std::format("{:02}:{:02}", t.tm_hour, t.tm_min);
  }

  // o ícone do aviso pelo app que mandou (.notif .ico)
  std::string glifoDoAviso(const Notification& n) {
    if (n.appName == "Motor") {
      return "file-text";
    }
    if (n.appName == "Noctalia Calendar" || n.category.value_or("").starts_with("calendar")) {
      return "calendar";
    }
    return "bell";
  }

  std::string duracao(const CalendarEvent& ev) {
    if (ev.allDay) {
      return "dia todo";
    }
    const auto min = std::chrono::duration_cast<std::chrono::minutes>(ev.end - ev.start).count();
    if (min <= 0) {
      return {};
    }
    if (min < 60) {
      return std::format("{} min", min);
    }
    return min % 60 == 0 ? std::format("{} h", min / 60) : std::format("{} h {} min", min / 60, min % 60);
  }

  void abrirNoNavegador(const char* url) {
    PanelManager::instance().closePanelById("meio");
    (void)net::openInBrowser(url);
  }

  void abrirAgenda(const std::string& data) {
    PanelManager::instance().closePanelById("meio");
    if (norvald::abrirNaAgenda()) norvald::abrirNaAgenda()(data);
  }

  void irParaTarefas() {
    PanelManager::instance().closePanelById("meio");
    if (norvald::abrirTarefas()) norvald::abrirTarefas()();
  }

  std::string dataDoCompromisso(const CalendarEvent& ev) {
    const std::tm t = local(std::chrono::system_clock::to_time_t(ev.start));
    return std::format("{:04}-{:02}-{:02}", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
  }

} // namespace

NorvaldMeioPanel::NorvaldMeioPanel(ControlCenterServices services, norvald::GoogleTarefas* tarefas)
    : m_svc(services), m_tarefas(tarefas), m_rapido(std::make_unique<NorvaldRapidoPanel>(services)) {}

void NorvaldMeioPanel::setAnimationManager(AnimationManager* mgr) noexcept {
  Panel::setAnimationManager(mgr);
  m_rapido->setAnimationManager(mgr);
}

void NorvaldMeioPanel::irPara(Pagina p) {
  if (p == m_pagina) return;
  m_pagina = p;
  if (p == Pagina::Sistema) {
    m_rapido->onOpen({}); // a cascata de entrada do rápido roda a cada vez que a página aparece
  }
  m_paginaSuja = true;
  pedirRedesenho();
}

// as duas abas no alto: a ativa em cobre (regra do cobre: estado ativo), a outra secundária
void NorvaldMeioPanel::refazerAbas() {
  if (m_abas == nullptr) return;
  const float s = contentScale();
  m_abas->clearChildren();
  const auto aba = [&](const char* nome, Pagina p) {
    m_abas->addChild(ui::button({.text = nome, .fontSize = e::tCorpo * s,
                                 .selected = m_pagina == p,
                                 .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s, .radius = e::raioControle * s,
                                 .onClick = [this, p] { depois([this, p] { irPara(p); }); },
                                 .configure = [ativa = m_pagina == p](Button& b) { norvald::relevo::tecla(b, ativa, 0.7F); }}));
  };
  aba("Dia", Pagina::Dia);
  aba("Sistema", Pagina::Sistema);
}

void NorvaldMeioPanel::aplicarPagina() {
  m_paginaSuja = false;
  refazerAbas();
  const bool sistema = m_pagina == Pagina::Sistema;
  const auto mostrar = [](Node* n, bool v) {
    if (n == nullptr) return;
    n->setVisible(v);
    n->setParticipatesInLayout(v);
  };
  mostrar(m_caixaSistema, sistema);
  mostrar(m_topoDia, !sistema);
  if (sistema) {
    mostrar(m_raiz, false);
    mostrar(m_ficha != nullptr ? m_ficha->parent() : nullptr, false);
    if (m_ficha != nullptr) m_ficha->clearChildren(); // sem ficha à vista, os relógios param
  } else {
    m_fichaSuja = true; // a ficha decide entre ela e as colunas
  }
}

NorvaldMeioPanel::~NorvaldMeioPanel() = default;

float NorvaldMeioPanel::preferredWidth() const { return scaled(kLargura); }

// 22/12 (ele: "se limita no dock"): na tela do Mac (800) o painel passava por cima do dock; em tela alta cabe inteiro
float NorvaldMeioPanel::preferredHeight() const {
  const float cheia = scaled(kAltura);
  if (m_svc.platform == nullptr) return cheia;
  // aberto por atalho não há pílula que diga a tela: vale a mais baixa, para nunca passar do rodapé
  float alturaTela = 0.0F;
  if (const auto* saida = m_svc.platform->findOutputByWl(norvald::IlhaControle::instancia().saida()); saida != nullptr) {
    alturaTela = static_cast<float>(saida->effectiveLogicalHeight());
  } else {
    for (const auto& o : m_svc.platform->outputs()) {
      const auto h = static_cast<float>(o.effectiveLogicalHeight());
      alturaTela = h > 0.0F && (alturaTela <= 0.0F || h < alturaTela) ? h : alturaTela;
    }
  }
  if (alturaTela <= 0.0F) return cheia;
  const bool dockFixo = m_svc.config == nullptr
      || (m_svc.config->config().dock.enabled && m_svc.config->config().dock.reservaDeFato());
  const float embaixo = dockFixo ? kReservaDock : e::rBloco;
  const float livre = alturaTela - scaled(kReservaTopo + embaixo);
  return std::clamp(livre, scaled(kAlturaMinima), cheia);
}

std::unique_ptr<Flex> NorvaldMeioPanel::coluna(float largura, float respiroH) {
  const float s = contentScale();
  auto col = ui::column({.align = FlexAlign::Stretch, .gap = 0.0F, .paddingV = kPadV * s, .paddingH = respiroH * s,
                         .fillHeight = true});
  norvald::relevo::pedra(*col, e::raioPainel * 0.8F * s);
  if (largura > 0.0F) {
    col->setMinWidth(largura * s);
    col->setMaxWidth(largura * s);
  } else {
    col->setFlexGrow(1.0F);
  }
  return col;
}

std::unique_ptr<Flex> NorvaldMeioPanel::cabecalho(const char* titulo, float tamanho) {
  const float s = contentScale();
  // .mcab: título que cresce e os links à direita; 10 px até o conteúdo
  return ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .height = 30 * s},
                 ui::label({.text = titulo, .fontSize = tamanho * s, .fontWeight = tamanho >= e::tSubtitulo ? FontWeight::SemiBold : FontWeight::Normal,
                            .color = e::tinta(), .flexGrow = 1.0F}));
}

// ── Avisos ─────────────────────────────────────────────────────────────────────

std::unique_ptr<Flex> NorvaldMeioPanel::cartaoAviso(std::uint32_t id) {
  const float s = contentScale();
  const NotificationHistoryEntry* entrada = m_svc.notifications->findHistoryEntry(id);
  if (entrada == nullptr) {
    return nullptr;
  }
  const Notification& n = entrada->notification;
  std::string titulo = n.summary.empty() ? n.appName : n.summary;
  std::string sub = n.body;
  std::ranges::replace(sub, '\n', ' ');

  auto texto = ui::column({.align = FlexAlign::Stretch, .gap = 1 * s, .flexGrow = 1.0F},
                          ui::label({.text = titulo, .fontSize = e::tCorpo * s, .fontWeight = FontWeight::SemiBold,
                                     .color = e::tinta(), .maxLines = 1}));
  if (!sub.empty()) {
    texto->addChild(ui::label({.text = sub, .fontSize = e::tLegenda * s, .color = e::tinta3(), .maxLines = 2}));
  }

  // 22/12: um aviso que já não tem quem o atenda (app fechado, casca reiniciada) fica para ler, sem botão mudo
  const bool responde = m_svc.notifications->responde(id);
  // a autorização de subir a janela sai na hora do clique, não depois
  const auto agir = [this, id](const std::string& chave, bool fecha) {
    const std::string senha = m_svc.platform != nullptr
        ? m_svc.platform->requestActivationToken(m_svc.platform->lastPointerSurface()) : std::string{};
    depois([this, id, chave, senha, fecha] {
      if (chave == "default") {
        (void)m_svc.notifications->clicar(id, senha);
      } else {
        (void)m_svc.notifications->invokeAction(id, chave, senha, true);
      }
      if (fecha) {
        PanelManager::instance().closePanelById("meio");
        return;
      }
      m_avisosSujos = true;
      pedirRedesenho();
    });
  };

  // .notif .lin: ícone 28 em quadro musgo .16, texto, hora à direita
  auto linha = ui::row(
      {.align = FlexAlign::Start, .gap = e::rGrupo * s},
      // v4 (22/12): quadro do ícone em papel apagado e glifo em tinta2, como .notif .ic do protótipo
      ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center,
               .fill = e::fio(0.08F, 0.10F), .radius = 8 * s,
               .border = e::fio(0.08F, 0.10F), .width = 30 * s, .height = 30 * s},
              ui::glyph({.glyph = glifoDoAviso(n), .glyphSize = e::iBotao * s, .color = e::tinta2()})),
      std::move(texto),
      ui::label({.text = quando(n), .fontSize = e::tLegenda * s, .color = e::tinta3()})
  );

  // v4: régua de espaço (12 · 16) e o cartão no papel apagado com fio fino, como .notif
  auto cartao = ui::column({.align = FlexAlign::Stretch, .gap = e::rGrupo * s, .paddingV = 10 * s, .paddingH = e::e3 * s,
                            .radius = e::raioCartao * s});
  cartao->setFill(norvald::relevo::tecla());
  const bool novo = !entrada->seen || m_novos.contains(id);
  cartao->setBackgroundFinish(norvald::relevo::juntar(norvald::relevo::alto(0.7F),
                                                      norvald::relevo::brilho(norvald::tomDoAviso(n), novo, 10.0F * s)));
  if (m_svc.notifications->clicavel(id)) {
    // o aviso inteiro é o botão que leva à origem
    auto paleta = norvald::paletas::icone();
    paleta.hover.bg = e::fio(0.05F, 0.06F);
    auto abrir = ui::button({.customPalette = paleta, .padding = 0.0F, .radius = 10 * s,
                             .onClick = [agir] { agir("default", true); }});
    linha->setFlexGrow(1.0F);
    abrir->addChild(std::move(linha));
    cartao->addChild(std::move(abrir));
  } else {
    cartao->addChild(std::move(linha));
  }

  // .acoes: o primeiro botão é o principal
  if (responde && n.actions.size() >= 2) {
    auto acoes = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s});
    for (std::size_t i = 0; i + 1 < n.actions.size() && i < kMaxNotificationActions; i += 2) {
      const std::string chave = n.actions[i];
      if (chave == "default" || chave == "inline-reply") {
        continue; // a ação padrão é o clique no aviso, não um botão
      }
      acoes->addChild(botaoPequeno(n.actions[i + 1], acoes->children().empty(), s,
                                   [agir, chave, abre = norvald::avisoPedeJanela(chave, n.actions[i + 1])] {
                                     agir(chave, abre);
                                   }));
    }
    if (!acoes->children().empty()) {
      cartao->addChild(std::move(acoes));
    }
  }
  return cartao;
}

void NorvaldMeioPanel::refazerAvisos() {
  if (m_rolaAvisos == nullptr || m_svc.notifications == nullptr) {
    return;
  }
  const float s = contentScale();
  Flex* lista = m_rolaAvisos->content();
  lista->clearChildren();
  lista->setAlign(FlexAlign::Stretch);
  lista->setGap(8 * s);

  const auto& historico = m_svc.notifications->history();
  int mostrados = 0;
  for (auto it = historico.rbegin(); it != historico.rend() && mostrados < 30; ++it) {
    if (auto c = cartaoAviso(it->notification.id); c != nullptr) {
      lista->addChild(std::move(c));
      ++mostrados;
    }
  }
  if (mostrados == 0) {
    // .vazio
    lista->addChild(vazioComGlifo("bell", "Nada novo.", s));
  }

  if (m_contaAvisos != nullptr) {
    m_contaAvisos->setText(historico.empty() ? std::string{} : std::to_string(historico.size()));
  }
  margemDaLista(*m_rolaAvisos, s);
  m_avisosMostrados = historico.size();
  m_avisoTopo = historico.empty() ? 0 : historico.back().notification.id;
  m_avisosSujos = false;
}

// ── Tarefas ────────────────────────────────────────────────────────────────────

void NorvaldMeioPanel::proximoFiltro() {
  // Todas → 1ª lista → 2ª … → Todas
  if (m_tarefas == nullptr || m_tarefas->listas().empty()) {
    m_filtro.clear();
    return;
  }
  const auto& listas = m_tarefas->listas();
  if (m_filtro.empty()) {
    m_filtro = listas.front().id;
    return;
  }
  const auto it = std::ranges::find_if(listas, [this](const auto& l) { return l.id == m_filtro; });
  m_filtro = (it == listas.end() || std::next(it) == listas.end()) ? std::string{} : std::next(it)->id;
}

std::unique_ptr<Flex> NorvaldMeioPanel::linhaTarefa(const norvald::Tarefa& t) {
  const float s = contentScale();
  const std::string hoje = hojeIso();
  const bool atrasada = !t.feita && !t.vence.empty() && t.vence < hoje;

  // small: lista (só em Todas) · prazo (.atr em vermelho quando atrasada)
  std::string sub = m_filtro.empty() ? t.lista : std::string{};
  if (!t.vence.empty()) {
    sub += (sub.empty() ? "" : " · ") + (atrasada ? "atrasada, era " + ddmm(t.vence) : "até " + ddmm(t.vence));
  }

  auto texto = ui::column({.align = FlexAlign::Stretch, .gap = 1 * s, .flexGrow = 1.0F},
                          ui::label({.text = t.titulo, .fontSize = e::tCorpo * s, .color = t.feita ? e::tinta3() : e::tinta(),
                                     .maxLines = 2}));
  if (!sub.empty()) {
    texto->addChild(ui::label({.text = sub, .fontSize = e::tLegenda * s,
                               .color = atrasada ? e::porModo(e::rgb(0xe08a7a), e::rgb(0x701f17)) : e::tinta3(), .maxLines = 1}));
  }

  const std::string listaId = t.listaId;
  const std::string id = t.id;
  // a caixa é um poço redondo; feita, enche de cobre
  auto caixa = ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center,
                        .fill = t.feita ? e::destaque() : norvald::relevo::poco(),
                        .radius = kCaixa * 0.5F * s, .border = t.feita ? e::transparente() : e::tinta3(),
                        .borderWidth = 1.0F * s, .width = kCaixa * s, .height = kCaixa * s});
  if (!t.feita) {
    caixa->setBackgroundFinish(norvald::relevo::fundo(0.6F));
  }
  if (t.feita) {
    caixa->addChild(ui::glyph({.glyph = "check", .glyphSize = e::iTexto * s, .color = e::sobreDestaque()}));
  }
  const bool feita = t.feita;
  // a área de clique não mede o filho: tamanho explícito (14/12, a grade de apps se amontoava por isso)
  auto marcar = ui::inputArea({.enabled = !id.empty(),
                               .width = kCaixa * s,
                               .height = kCaixa * s,
                               .onClick = [this, listaId, id, feita](const InputArea::PointerData&) {
                                 depois([this, listaId, id, feita] { m_tarefas->concluir(listaId, id, !feita); });
                               }},
                              std::move(caixa));

  // 25/12 (ele: "não preciso escrever na ilha"): aqui só se conclui; o resto da linha abre o app Tarefas
  auto abrir = ui::button({.contentAlign = ButtonContentAlign::Start, .customPalette = norvald::paletas::navegacao(),
                           .paddingV = e::rGrupo * s, .paddingH = 0.0F, .flexGrow = 1.0F, .onClick = [] { depois(irParaTarefas); }});
  abrir->addChild(std::move(texto));
  auto linha = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingH = e::rColado * s}, std::move(marcar),
                       std::move(abrir));
  auto peca = ui::column({.align = FlexAlign::Stretch, .gap = 0.0F, .paddingH = e::rGrupo * s}, std::move(linha));
  norvald::relevo::pedra(*peca, e::raioCartao * s);
  peca->setBackgroundFinish(norvald::relevo::alto(0.7F));
  return peca;
}

void NorvaldMeioPanel::refazerTarefas() {
  if (m_rolaTarefas == nullptr || m_tarefas == nullptr) {
    return;
  }
  const float s = contentScale();
  Flex* lista = m_rolaTarefas->content();
  lista->clearChildren();
  lista->setAlign(FlexAlign::Stretch);
  lista->setGap(e::rGrupo * s);
  margemDaLista(*m_rolaTarefas, s);

  // o link do filtro: "Todas" ou o nome da lista (no protótipo, "Só de Exemplo")
  std::string nomeFiltro = "Todas as listas";
  for (const auto& l : m_tarefas->listas()) {
    if (l.id == m_filtro) {
      nomeFiltro = l.nome;
    }
  }

  std::vector<const norvald::Tarefa*> visiveis;
  for (const auto& t : m_tarefas->tarefas()) {
    if (m_filtro.empty() || t.listaId == m_filtro) {
      visiveis.push_back(&t);
    }
  }
  const auto feitas = std::ranges::count_if(visiveis, [](const norvald::Tarefa* x) { return x->feita; });
  const auto total = static_cast<std::ptrdiff_t>(visiveis.size());
  if (m_listaVista != nullptr) m_listaVista->setText(nomeFiltro);
  if (m_contaTarefas != nullptr) {
    m_contaTarefas->setText(m_tarefas->lido() ? std::format("{} {}, {} {}", total - feitas, total - feitas == 1 ? "aberta" : "abertas", feitas, feitas == 1 ? "feita" : "feitas") : std::string{});
  }
  // abertas primeiro (atrasadas no topo, depois pelo prazo), feitas no fim
  const std::string hoje = hojeIso();
  std::ranges::stable_sort(visiveis, [&hoje](const norvald::Tarefa* a, const norvald::Tarefa* b) {
    if (a->feita != b->feita) {
      return !a->feita;
    }
    const bool atrA = !a->vence.empty() && a->vence < hoje;
    const bool atrB = !b->vence.empty() && b->vence < hoje;
    if (atrA != atrB) {
      return atrA;
    }
    return (a->vence.empty() ? "9999" : a->vence) < (b->vence.empty() ? "9999" : b->vence);
  });
  for (const auto* t : visiveis) {
    lista->addChild(linhaTarefa(*t));
  }

  std::string vazio;
  if (!m_tarefas->erro().empty()) {
    // 22/12/2026: erro vira aviso (vinho) com o que fazer, não uma linha cobre solta
    lista->addChild(norvald::padroes::aviso(norvald::padroes::Tom::Erro, "O Google não respondeu",
                                            m_tarefas->erro() + " · tente de novo em instantes", s));
  } else if (!m_tarefas->lido()) {
    lista->addChild(norvald::esqueletoLista(4, s));
  } else if (visiveis.empty()) {
    vazio = "Nada por fazer.";
  }
  if (!vazio.empty()) {
    lista->addChild(vazioComGlifo("check", vazio, s));
  }
  m_revisaoTarefas = m_tarefas->revisao();
  m_tarefasSujas = false;
}

// ── Agenda ─────────────────────────────────────────────────────────────────────

void NorvaldMeioPanel::verDia(std::optional<std::chrono::year_month_day> dia) {
  m_diaVisto = dia;
  m_agendaSuja = true;
  pedirRedesenho();
}

// 25/12 (protótipo da ilha com mola, aprovado): o mês volta à ilha; o dia escolhido aparece na coluna Hoje.
void NorvaldMeioPanel::refazerAgenda() {
  if (m_colAgenda == nullptr) {
    return;
  }
  using namespace std::chrono;
  const float s = contentScale();
  m_colAgenda->clearChildren();
  static const std::vector<CalendarEvent> nenhum;
  const bool temDados = m_svc.calendar != nullptr && m_svc.calendar->hasData();
  const auto& eventos = temDados ? m_svc.calendar->snapshot().events : nenhum;
  if (temDados) m_eventosMostrados = eventos.size();
  const auto hoje = norvald::diaLocal(system_clock::now());
  const auto dia = m_diaVisto.value_or(hoje);
  const auto mes = m_mesVisto.value_or(year_month{dia.year(), dia.month()});

  auto cab = cabecalho("Agenda", e::tSubtitulo);
  cab->addChild(link("Abrir Agenda", s, [] { depois([] { abrirAgenda(hojeIso()); }); }));
  m_colAgenda->addChild(std::move(cab));
  m_colAgenda->addChild(ui::row(
      {.align = FlexAlign::End, .gap = e::rGrupo * s},
      ui::label({.text = std::format("{:02}/{:02}", static_cast<unsigned>(hoje.day()), static_cast<unsigned>(hoje.month())),
                 .fontSize = e::tHeroi * s, .fontFamily = std::string(e::fonteSerifa), .color = e::tinta()}),
      ui::label({.text = kDia[weekday(sys_days(hoje)).c_encoding()], .fontSize = e::tCorpo * s, .color = e::tinta2(),
                 .flexGrow = 1.0F})
  ));

  // o próximo compromisso é uma tecla que abre a Agenda
  if (const auto prox = norvald::proximoCompromisso(eventos, system_clock::now()); prox.ha) {
    auto tecla = ui::button({.contentAlign = ButtonContentAlign::Start, .paddingV = e::rGrupo * s, .paddingH = e::e3 * s,
                             .radius = e::raioCartao * s, .onClick = [] { depois([] { abrirAgenda(hojeIso()); }); },
                             .configure = [](Button& b) { norvald::relevo::tecla(b); }});
    tecla->addChild(ui::column({.align = FlexAlign::Stretch, .gap = 1 * s, .flexGrow = 1.0F},
                               ui::label({.text = std::format("A seguir, às {}, {}", prox.hora, prox.quando),
                                          .fontSize = e::tLegenda * s, .color = e::tinta2(), .maxLines = 1}),
                               ui::label({.text = prox.titulo, .fontSize = e::tSubtitulo * s,
                                          .fontFamily = std::string(e::fonteSerifa), .color = e::tinta(), .maxLines = 1})));
    m_colAgenda->addChild(std::move(tecla));
  }

  const auto setaMes = [&](int passo) {
    const auto destino = mes + months{passo};
    return ui::button({.glyph = passo < 0 ? "chevron-left" : "chevron-right", .glyphSize = e::iTexto * s, .padding = 0.0F,
                       .radius = 14 * s, .width = e::alturaBotaoCompacto * s, .height = e::alturaBotaoCompacto * s,
                       .onClick = [this, destino] {
                         depois([this, destino] {
                           m_mesVisto = destino;
                           m_agendaSuja = true;
                           pedirRedesenho();
                         });
                       },
                       .configure = [](Button& b) { norvald::relevo::tecla(b, false, 0.6F); }});
  };
  std::string nomeMes = kMes[static_cast<unsigned>(mes.month()) - 1];
  m_colAgenda->addChild(ui::row(
      {.align = FlexAlign::Center, .gap = e::rGrupo * s},
      ui::label({.text = std::format("{} de {}", nomeMes, static_cast<int>(mes.year())), .fontSize = e::tCorpo * s,
                 .fontWeight = FontWeight::SemiBold, .color = e::tinta(), .flexGrow = 1.0F}),
      setaMes(-1), setaMes(1)
  ));

  // o mês num poço: seis semanas fixas, para a coluna não dançar de um mês para o outro
  auto poco = ui::column({.align = FlexAlign::Stretch, .gap = 0.0F, .padding = e::rGrupo * s, .flexGrow = 1.0F});
  norvald::relevo::poco(*poco, e::raioCartao * s);
  auto semana = ui::row({.align = FlexAlign::Center});
  for (const char* d : {"d", "s", "t", "q", "q", "s", "s"}) {
    semana->addChild(ui::label({.text = d, .fontSize = e::tLegenda * s, .color = e::tinta3(), .textAlign = TextAlign::Center,
                                .flexGrow = 1.0F}));
  }
  poco->addChild(std::move(semana));
  const float casa = (kLarguraAgenda - 2.0F * kPadH - 2.0F * e::rGrupo) / 7.0F;
  const sys_days primeiro{mes / 1};
  const sys_days comeco = primeiro - days{weekday(primeiro).c_encoding()};
  for (int l = 0; l < 6; ++l) {
    auto linha = ui::row({.align = FlexAlign::Center, .flexGrow = 1.0F});
    for (int c = 0; c < 7; ++c) {
      const year_month_day d{comeco + days{l * 7 + c}};
      const bool doMes = d.month() == mes.month();
      const bool eHoje = d == hoje;
      const bool escolhido = d == dia;
      const bool marcado = temDados && !norvald::compromissosDoDia(eventos, d).empty();
      auto paleta = norvald::paletas::icone();
      const auto cor = eHoje ? e::sobreDestaque() : doMes ? e::tinta() : e::tinta3();
      if (eHoje) {
        paleta.normal.bg = e::cobre();
        paleta.hover.bg = e::cobreClaro();
      } else if (escolhido) {
        paleta.normal.bg = norvald::relevo::tecla();
      }
      auto botao = ui::button({.contentAlign = ButtonContentAlign::Center, .customPalette = paleta, .padding = 0.0F,
                               .radius = kAlturaDia * 0.5F * s, .width = kAlturaDia * s, .height = kAlturaDia * s,
                               .onClick = [this, d, eHoje] {
                                 depois([this, d, eHoje] {
                                   if (!eHoje) m_mesVisto = std::chrono::year_month{d.year(), d.month()};
                                   verDia(eHoje ? std::nullopt : std::optional{d});
                                 });
                               }});
      if (eHoje || escolhido) {
        botao->setBackgroundFinish(norvald::relevo::alto(0.5F));
      }
      botao->addChild(ui::column(
          {.align = FlexAlign::Center, .justify = FlexJustify::Center, .gap = 0.0F},
          ui::label({.text = std::to_string(static_cast<unsigned>(d.day())), .fontSize = e::tCorpo * s, .color = cor}),
          ui::box({.fill = marcado ? (eHoje ? e::sobreDestaque() : e::cobre()) : e::transparente(), .radius = 1.5F * s,
                   .width = 3 * s, .height = 3 * s})
      ));
      linha->addChild(ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center, .width = casa * s},
                              std::move(botao)));
    }
    poco->addChild(std::move(linha));
  }
  m_colAgenda->addChild(std::move(poco));

  refazerHoje();
  refazerClima();
  m_agendaSuja = false;
}

// o dia escolhido, em cima dos avisos: hoje, ou o que ele clicou no mês
void NorvaldMeioPanel::refazerHoje() {
  if (m_colHoje == nullptr) {
    return;
  }
  const float s = contentScale();
  m_colHoje->clearChildren();
  static const std::vector<CalendarEvent> nenhum;
  const bool temDados = m_svc.calendar != nullptr && m_svc.calendar->hasData();
  const auto& eventos = temDados ? m_svc.calendar->snapshot().events : nenhum;
  const auto dia = m_diaVisto.value_or(norvald::diaLocal(std::chrono::system_clock::now()));
  const std::string titulo = !m_diaVisto.has_value() ? std::string("Hoje")
      : std::format("{}, {}", kDia[std::chrono::weekday(std::chrono::sys_days(dia)).c_encoding()],
                    static_cast<unsigned>(dia.day()));
  auto cab = cabecalho(titulo.c_str(), e::tSubtitulo);
  if (m_diaVisto.has_value()) {
    cab->addChild(link("Hoje", s, [this] {
      depois([this] {
        m_mesVisto.reset();
        verDia(std::nullopt);
      });
    }));
  }
  m_colHoje->addChild(std::move(cab));

  // .ev-l: barra âmbar de 3 px, hora em negrito e o título; a agenda embaixo em tinta3
  auto linhaEvento = [s](const CalendarEvent& ev) -> std::unique_ptr<Node> {
    const std::tm t = local(std::chrono::system_clock::to_time_t(ev.start));
    const std::string hora = ev.allDay ? "dia todo" : std::format("{:02}:{:02}", t.tm_hour, t.tm_min);
    auto conteudo = ui::column(
        {.align = FlexAlign::Stretch, .gap = 0.0F, .flexGrow = 1.0F},
        ui::row({.align = FlexAlign::Stretch, .gap = e::rGrupo * s, .paddingV = e::rGrupo * s, .paddingH = e::rGrupo * s},
                ui::box({.fill = e::ambar(), .radius = 2 * s, .width = 3 * s}),
                ui::column({.align = FlexAlign::Stretch, .gap = 1 * s, .flexGrow = 1.0F},
                           ui::row({.gap = e::rColado * s},
                                   ui::label({.text = hora, .fontSize = e::tCorpo * s,
                                              .color = e::tinta()}),
                                   ui::label({.text = ev.title, .fontSize = e::tCorpo * s, .color = e::tinta(),
                                              .maxLines = 3, .flexGrow = 1.0F})), // 22/12: o título quebra em vez de cortar
                           // embaixo a duração, como no protótipo ("1 h"); o nome da agenda era o e-mail dele
                           ui::label({.text = duracao(ev), .fontSize = e::tLegenda * s, .color = e::tinta3(),
                                      .maxLines = 1})))
    );
    // o compromisso inteiro é clicável: abre a Agenda no dia dele
    auto toque = ui::button({.contentAlign = ButtonContentAlign::Start,
                             .customPalette = norvald::paletas::navegacao(), .padding = 0.0F,
                             .onClick = [data = dataDoCompromisso(ev)] { depois([data] { abrirAgenda(data); }); }});
    toque->addChild(std::move(conteudo));
    return toque;
  };

  // a lista do dia mora num poço e rola quando passa dele
  const auto doDia = norvald::compromissosDoDia(eventos, dia);
  const bool vazio = temDados && doDia.empty();
  auto poco = ui::column({.align = FlexAlign::Stretch, .justify = FlexJustify::Center, .padding = e::rColado * s,
                          .height = (vazio ? kPocoHojeVazio : kPocoHoje) * s});
  norvald::relevo::poco(*poco, e::raioCartao * s);
  if (vazio) {
    poco->addChild(ui::row({.paddingH = e::rGrupo * s},
                           ui::label({.text = "Nada marcado.", .fontSize = e::tCorpo * s, .color = e::tinta3()})));
    m_colHoje->addChild(std::move(poco));
    return;
  }
  ScrollView* rolagem = nullptr;
  poco->addChild(ui::scrollView({.out = &rolagem, .scrollbarVisible = true, .flexGrow = 1.0F}));
  Flex* lista = rolagem->content();
  lista->setAlign(FlexAlign::Stretch);
  lista->setGap(0.0F);
  if (!temDados) {
    lista->addChild(norvald::esqueletoLista(2, s));
  } else {
    for (const auto* ev : doDia) lista->addChild(linhaEvento(*ev));
  }
  m_colHoje->addChild(std::move(poco));
}

// 14/12, ele: "o clima poderia estar em um chip separado". Vidro próprio à direita da faixa dos espaços.
void NorvaldMeioPanel::refazerClima() {
  if (m_clima == nullptr) {
    return;
  }
  const float s = contentScale();
  m_clima->clearChildren();
  const bool tem = m_svc.weather != nullptr && m_svc.weather->hasData();
  // m_clima -> botão do chip -> vidro (caixaClima)
  Node* botao = m_clima->parent();
  if (Node* caixa = botao != nullptr ? botao->parent() : nullptr; caixa != nullptr) {
    caixa->setVisible(tem);
    caixa->setParticipatesInLayout(tem);
  }
  if (!tem) {
    return;
  }
  const auto& w = m_svc.weather->snapshot();
  std::string detalhe = WeatherService::descriptionForCode(w.current.weatherCode);
  if (!w.forecastDays.empty()) {
    detalhe += std::format(" · máx {:.0f}°", m_svc.weather->displayTemperature(w.forecastDays.front().temperatureMaxC));
  }
  m_clima->addChild(ui::glyph({.glyph = std::string(WeatherService::glyphForCode(w.current.weatherCode, w.current.isDay)),
                               .glyphSize = e::iDestaque * s, .color = e::ambar()}));
  m_clima->addChild(ui::column(
      {.align = FlexAlign::Start, .gap = 1 * s},
      ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s},
              ui::label({.text = std::format("{:.0f}°", m_svc.weather->displayTemperature(w.current.temperatureC)),
                         .fontSize = e::tSubtitulo * s, .fontWeight = FontWeight::SemiBold, .color = e::tinta()}),
              ui::label({.text = w.locationName, .fontSize = e::tCorpo * s, .color = e::tinta2(), .maxLines = 1})),
      ui::label({.text = detalhe, .fontSize = e::tLegenda * s, .color = e::tinta3(), .maxLines = 1})
  ));
}

void NorvaldMeioPanel::refazerFaixa() {
  m_faixaSuja = false;
  if (m_rolaFaixa == nullptr) {
    return;
  }
  const float s = contentScale();
  Flex* lista = m_rolaFaixa->content();
  m_faixa.soltar();
  lista->clearChildren();
  lista->setAlign(FlexAlign::Stretch);
  lista->setPadding(kRespiroFaixa * s, e::rCartao * s);

  lista->addChild(m_faixa.montar(
      norvald::espacosEmUso(m_svc.platform), s,
      [this](const std::string& id) {
        if (m_svc.platform != nullptr) m_svc.platform->activateWorkspace(id);
        // o losango corre até o escolhido e o painel sai
        if (m_animations != nullptr) {
          m_faixa.correr(*m_animations, id, [] { depois([] { PanelManager::instance().closePanelById("meio"); }); });
        } else {
          depois([] { PanelManager::instance().closePanelById("meio"); });
        }
      },
      [] {
        depois([] {
          auto& pm = PanelManager::instance();
          pm.closePanelById("meio");
          pm.openPanel("espacos", PanelOpenRequest{.context = "novo"});
        });
      }
  ));
}

// a ficha do clima toma o lugar das três colunas; "Voltar" ou outro clique no chip devolve
void NorvaldMeioPanel::mostrarFicha(bool aberta) {
  m_fichaAberta = aberta;
  m_fichaSuja = true;
  pedirRedesenho();
}

void NorvaldMeioPanel::refazerFicha() {
  m_fichaSuja = false;
  if (m_ficha == nullptr || m_raiz == nullptr || m_pagina == Pagina::Sistema) {
    return;
  }
  const bool tem = m_svc.weather != nullptr && m_svc.weather->hasData();
  const bool ver = m_fichaAberta && tem;
  m_ficha->clearChildren();
  if (ver) {
    m_ficha->addChild(norvald::montarFichaClima(*m_svc.weather, contentScale(), [this] {
      depois([this] { mostrarFicha(false); });
    }));
  }
  if (Node* caixa = m_ficha->parent(); caixa != nullptr) {
    caixa->setVisible(ver);
    caixa->setParticipatesInLayout(ver);
  }
  m_raiz->setVisible(!ver);
  m_raiz->setParticipatesInLayout(!ver);
}

// ── Montagem ───────────────────────────────────────────────────────────────────

void NorvaldMeioPanel::create() {
  const float s = contentScale();
  auto raiz = ui::row({.out = &m_raiz, .align = FlexAlign::Stretch, .gap = kMargem * s, .flexGrow = 1.0F});

  // 25/12 (protótipo aprovado): Agenda | Tarefas | Hoje com os avisos embaixo, cada coluna uma pedra na bandeja
  auto colAgenda = coluna(kLarguraAgenda);
  colAgenda->setGap(e::rGrupo * s);
  m_colAgenda = colAgenda.get();
  raiz->addChild(std::move(colAgenda));

  // Tarefas: só reflete e conclui; escrever é no app (ele, 25/12)
  auto colTarefas = coluna(0.0F, 0.0F);
  auto cabTarefas = cabecalho("Tarefas", e::tSubtitulo);
  cabTarefas->addChild(link("Outra lista", s, [this] {
    depois([this] {
      proximoFiltro();
      m_tarefasSujas = true;
      pedirRedesenho();
    });
  }));
  cabTarefas->addChild(link("Abrir Tarefas", s, [] { depois(irParaTarefas); }));
  m_cabTarefas = cabTarefas.get();
  colTarefas->addChild(recuado(std::move(cabTarefas), s));
  colTarefas->addChild(recuado(ui::label({.out = &m_listaVista, .text = "Todas as listas", .fontSize = e::tDisplay * s,
                                  .fontFamily = std::string(e::fonteSerifa), .color = e::tinta(), .maxLines = 1}), s));
  colTarefas->addChild(recuado(ui::label({.out = &m_contaTarefas, .fontSize = e::tCorpo * s, .color = e::tinta2(), .maxLines = 1}), s));
  colTarefas->addChild(ui::scrollView({.out = &m_rolaTarefas, .scrollbarVisible = true, .viewportPaddingH = 0.0F, .viewportPaddingV = 0.0F,
                                        .flexGrow = 1.0F}));
  raiz->addChild(std::move(colTarefas));

  auto colDireita = coluna(kLarguraHoje, 0.0F);
  colDireita->addChild(ui::column({.out = &m_colHoje, .align = FlexAlign::Stretch, .gap = e::rColado * s, .paddingH = kPadH * s}));
  colDireita->addChild(ui::row({.height = e::rGrupo * s}));
  // "Limpar" esvazia o histórico (o Não perturbe fica só no painel rápido, R3)
  auto cabAvisos = cabecalho("Avisos", e::tSubtitulo);
  cabAvisos->addChild(ui::label({.out = &m_contaAvisos, .fontSize = e::tLegenda * s, .color = e::tinta2()}));
  cabAvisos->addChild(link("Limpar", s, [this] {
    depois([this] {
      m_svc.notifications->clearHistory();
      m_avisosSujos = true;
      pedirRedesenho();
    });
  }));
  colDireita->addChild(recuado(std::move(cabAvisos), s));
  colDireita->addChild(ui::scrollView({.out = &m_rolaAvisos, .scrollbarVisible = true, .viewportPaddingH = 0.0F, .viewportPaddingV = 0.0F,
                                        .flexGrow = 1.0F}));
  colDireita->addChild(ui::row({.height = e::rGrupo * s}));
  auto cabNotas = cabecalho("Notas", e::tSubtitulo);
  const auto abrirNotas = [this] {
    const std::string senha = m_svc.platform != nullptr
        ? m_svc.platform->requestActivationToken(m_svc.platform->lastPointerSurface()) : std::string{};
    depois([senha] {
      PanelManager::instance().closePanelById("meio");
      (void)process::runAsync(std::vector<std::string>{"norvald-editor", "--notas"}, senha);
    });
  };
  cabNotas->addChild(link("Abrir Notas", s, abrirNotas));
  colDireita->addChild(recuado(std::move(cabNotas), s));
  auto pocoNotas = ui::column({.out = &m_colNotas, .align = FlexAlign::Stretch, .gap = 0.0F, .padding = e::rColado * s});
  norvald::relevo::poco(*pocoNotas, e::raioCartao * s);
  // lidas uma vez ao abrir: o painel vive segundos e não vigia a pasta
  const auto notas = norvald::notasRecentes(norvald::pastaDasNotas(), kNotas);
  for (const auto& n : notas) {
    auto nota = ui::button({.contentAlign = ButtonContentAlign::Start, .customPalette = norvald::paletas::navegacao(),
                            .paddingV = e::rColado * s, .paddingH = e::rGrupo * s, .onClick = abrirNotas});
    auto texto = ui::column({.align = FlexAlign::Stretch, .gap = 0.0F, .flexGrow = 1.0F},
                            ui::label({.text = n.titulo, .fontSize = e::tCorpo * s, .color = e::tinta(), .maxLines = 1}));
    if (!n.trecho.empty()) {
      texto->addChild(ui::label({.text = n.trecho, .fontSize = e::tLegenda * s, .color = e::tinta3(), .maxLines = 1}));
    }
    nota->addChild(std::move(texto));
    m_colNotas->addChild(std::move(nota));
  }
  if (notas.empty()) {
    m_colNotas->addChild(ui::label({.text = "Nenhuma nota ainda.", .fontSize = e::tCorpo * s, .color = e::tinta3()}));
  }
  colDireita->addChild(recuado(std::move(pocoNotas), s));
  raiz->addChild(std::move(colDireita));

  m_tarefasSujas = m_avisosSujos = m_agendaSuja = m_faixaSuja = true;
  // 25/12: um corpo só (a bandeja), que nasce da pílula com a mola; os blocos de dentro são pedra e poço
  const auto pedra = [s](Flex& f) { norvald::relevo::pedra(f, e::raioPainel * 0.8F * s); };
  auto externo = ui::column({.out = &m_externo, .align = FlexAlign::Stretch, .gap = kMargem * s, .padding = kMargem * s});
  auto corpo = norvald::relevo::corpo(e::raioPainel * s);
  corpo->setSize(preferredWidth(), preferredHeight());
  m_corpo = static_cast<Box*>(externo->addChild(std::move(corpo)));
  // abas Dia | Sistema e os espaços na mesma linha: na tela do Mac, a linha a mais tirava altura do calendário
  auto abas = ui::row({.out = &m_abas, .align = FlexAlign::Center, .gap = e::rGrupo * s});
  auto topo = ui::row({.out = &m_topo, .align = FlexAlign::Stretch, .gap = kMargem * s});
  topo->addChild(std::move(abas));
  // 14/12: o vidro fica num invólucro; o que é refeito (tirando todos os filhos) fica sem fundo.
  // Com o fundo no próprio Flex, a limpeza apagava o nó do fundo e o layout seguinte derrubava a casca.
  // 21/12 (v4, ele): no clique a música sai (fica só na ilha espiada) e os Espaços vão de ponta a ponta; o clima fica no chip.
  auto caixaFaixa = ui::row({.align = FlexAlign::Stretch, .flexGrow = 1.0F});
  norvald::relevo::poco(*caixaFaixa, e::raioPainel * 0.8F * s);
  m_topoDia = caixaFaixa.get();
  caixaFaixa->addChild(ui::scrollView({.out = &m_rolaFaixa, .scrollbarVisible = false, .viewportPaddingH = 0.0F,
                                        .viewportPaddingV = 0.0F, .flexGrow = 1.0F}));
  topo->addChild(std::move(caixaFaixa));
  // 22/12 (v4): o chip do clima saiu daqui; o clima fica na própria ilha (#meio .clima{display:none} no protótipo)
  externo->addChild(std::move(topo));
  externo->addChild(std::move(raiz));
  // ficha do clima: nasce escondida, no lugar das colunas quando aberta
  auto caixaFicha = ui::row({.align = FlexAlign::Stretch, .flexGrow = 1.0F, .visible = false,
                             .participatesInLayout = false});
  pedra(*caixaFicha);
  caixaFicha->addChild(ui::column({.out = &m_ficha, .align = FlexAlign::Stretch, .flexGrow = 1.0F}));
  externo->addChild(std::move(caixaFicha));
  // página Sistema: o rápido inteiro, na largura dele
  auto caixaSistema = ui::row({.align = FlexAlign::Start, .justify = FlexJustify::Center, .flexGrow = 1.0F,
                               .visible = false, .participatesInLayout = false});
  m_caixaSistema = caixaSistema.get();
  // 25/12 (ele: "melhor encolher"): sem cartão em volta; o corpo da ilha é que fica do tamanho do conteúdo
  m_rapido->setContentScale(s);
  m_rapido->create();
  // rola por dentro quando não cabe (lista do Wi-Fi aberta na tela do Mac)
  caixaSistema->addChild(ui::scrollView({.out = &m_rolaSistema, .scrollbarVisible = true,
                                         .viewportPaddingH = 0.0F, .viewportPaddingV = 0.0F}));
  m_rolaSistema->content()->setAlign(FlexAlign::Stretch);
  m_rolaSistema->content()->setPadding(kFolgaSistema * s); // a sombra das peças
  if (auto r = m_rapido->releaseRoot()) m_rolaSistema->content()->addChild(std::move(r));
  externo->addChild(std::move(caixaSistema));
  m_paginaSuja = true;
  setRoot(std::move(externo));
}

void NorvaldMeioPanel::onOpen(std::string_view context) {
  m_fichaAberta = context == "clima"; // "clima" abre direto na ficha
  m_pagina = context == "sistema" ? Pagina::Sistema : Pagina::Dia; // a ilha sempre abre no Dia
  m_paginaSuja = true;
  if (m_pagina == Pagina::Sistema) m_rapido->onOpen({});
  m_fichaSuja = true;
  m_faixaSuja = true;
  norvald::IlhaControle::instancia().meioAberto(); // a ilha vira "aberta" (v4, U2)
  m_filtro.clear();
  m_diaVisto.reset();
  m_tarefasSujas = m_avisosSujos = m_agendaSuja = true;
  if (m_tarefas != nullptr) {
    m_tarefas->atualizar();
  }
  m_mesVisto.reset();
  m_novos.clear();
  if (m_svc.notifications != nullptr) {
    for (const auto& h : m_svc.notifications->history()) {
      if (!h.seen) m_novos.insert(h.notification.id);
    }
    m_svc.notifications->markNotificationHistorySeen();
  }
}

void NorvaldMeioPanel::onClose() {
  m_rapido->onClose();
  if (m_animations != nullptr) m_animations->cancel(m_animTamanho);
  m_animTamanho = 0;
  m_alvo = m_tamanho = {};
  m_corpo = nullptr;
  m_topo = nullptr;
  m_colHoje = nullptr;
  m_contaAvisos = m_listaVista = m_contaTarefas = nullptr;
  m_novos.clear();
  m_abas = nullptr;
  m_rolaSistema = nullptr;
  m_faixa.soltar();
  m_topoDia = m_caixaSistema = nullptr;
  m_rolaFaixa = nullptr;
  m_ficha = nullptr;
  m_raiz = m_colAgenda = m_cabTarefas = nullptr;
  m_externo = m_clima = nullptr;
  m_rolaAvisos = m_rolaTarefas = nullptr;
  m_colNotas = nullptr;
  m_revisaoTarefas = UINT64_MAX;
  m_avisosMostrados = m_eventosMostrados = SIZE_MAX;
  clearReleasedRoot();
  norvald::IlhaControle::instancia().meioFechado();
}

void NorvaldMeioPanel::corpoDaMola(float x, float largura, float altura) {
  if (m_corpo != nullptr) {
    m_corpo->setPosition(x, 0.0F);
    m_corpo->setSize(largura, altura);
  }
}

float NorvaldMeioPanel::alturaDoTopo() const {
  return std::max(norvald::faixa::altura(norvald::espacosEmUso(m_svc.platform).size()) + 2.0F * kRespiroFaixa, kAlturaAbas);
}

std::optional<std::pair<float, float>> NorvaldMeioPanel::tamanhoDoCorpo() const {
  return m_alvo.first > 0.0F ? std::optional{m_tamanho} : std::nullopt;
}

// o corpo estica ou encolhe até o tamanho da página, com a mola da ilha; o primeiro tamanho entra direto
void NorvaldMeioPanel::irParaTamanho(float largura, float altura) {
  const std::pair<float, float> alvo{largura, altura};
  if (std::abs(alvo.first - m_alvo.first) < 0.5F && std::abs(alvo.second - m_alvo.second) < 0.5F) return;
  const bool primeiro = m_alvo.first <= 0.0F;
  m_alvo = alvo;
  if (primeiro || m_animations == nullptr) {
    m_tamanho = alvo;
    depois([] { PanelManager::instance().refazerCorpo(); });
    return;
  }
  m_animations->cancel(m_animTamanho);
  m_animTamanho = m_animations->animate(0.0F, 1.0F, norvald::efeito::kMolaIlhaMs, Easing::Linear,
                                        [this, de = m_tamanho](float t) {
                                          const float p = norvald::efeito::molaDaIlha(t, 0.88F);
                                          m_tamanho = {de.first + (m_alvo.first - de.first) * p,
                                                       de.second + (m_alvo.second - de.second) * p};
                                          PanelManager::instance().refazerCorpo();
                                        });
}

void NorvaldMeioPanel::doLayout(Renderer& renderer, float width, float height) {
  if (m_externo == nullptr) {
    return;
  }
  if (m_pagina == Pagina::Sistema && m_rolaSistema != nullptr) {
    // a página tem a altura do próprio conteúdo, até o que sobra embaixo das abas
    const float s = contentScale();
    m_rapido->prepararBandeja(renderer);
    const float natural = m_rapido->measureContentHeight(renderer, e::larguraRapido * s) + 2.0F * kFolgaSistema * s;
    const float fixo = (kAlturaAbas + 3.0F * kMargem) * s;
    const float rola = std::max(1.0F, std::min(natural, height - fixo));
    m_rolaSistema->setSize((e::larguraRapido + 2.0F * kFolgaSistema) * s, rola);
    if (m_topo != nullptr) fixarAltura(*m_topo, kAlturaAbas * s);
    if (m_abas != nullptr) m_abas->setPadding(0.0F, 0.0F, 0.0F, kFolgaSistema * s); // alinha com as peças
    m_externo->setPadding(kMargem * s, (width - kLarguraSistema * s) * 0.5F + kMargem * s);
    irParaTamanho(kLarguraSistema * s, fixo + rola);
  } else {
    if (m_topo != nullptr) fixarAltura(*m_topo, alturaDoTopo() * contentScale());
    if (m_abas != nullptr) m_abas->setPadding(0.0F);
    m_externo->setPadding(kMargem * contentScale());
    irParaTamanho(width, height);
  }
  m_externo->setSize(width, height);
  m_externo->layout(renderer);
  m_faixa.posicionar();
}

void NorvaldMeioPanel::doUpdate(Renderer& renderer) {
  if (m_raiz == nullptr) {
    return;
  }
  if (m_faixaSuja) {
    refazerFaixa();
  }
  if (m_paginaSuja) {
    aplicarPagina();
  }
  if (m_fichaSuja) {
    refazerFicha();
  }
  if (m_pagina == Pagina::Sistema) {
    m_rapido->update(renderer);
  }
  if (m_svc.notifications != nullptr) {
    const auto& h = m_svc.notifications->history();
    const std::uint32_t topo = h.empty() ? 0 : h.back().notification.id;
    if (m_avisosSujos || h.size() != m_avisosMostrados || topo != m_avisoTopo) {
      refazerAvisos();
    }
  }
  if (m_tarefas != nullptr && (m_tarefasSujas || m_tarefas->revisao() != m_revisaoTarefas)) {
    refazerTarefas();
  }
  const std::size_t eventos =
      m_svc.calendar != nullptr && m_svc.calendar->hasData() ? m_svc.calendar->snapshot().events.size() : 0;
  if (m_agendaSuja || eventos != m_eventosMostrados) {
    refazerAgenda();
  }
}
