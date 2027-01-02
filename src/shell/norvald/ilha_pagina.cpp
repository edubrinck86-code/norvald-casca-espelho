#include "shell/norvald/ilha_pagina.h"

#include "calendar/calendar_service.h"
#include "compositors/compositor_platform.h"
#include "config/config_service.h"
#include "core/deferred_call.h"
#include "notification/notification_manager.h"
#include "render/scene/input_area.h"
#include "shell/norvald/ilha_pecas.h"
#include "shell/panel/panel_manager.h"
#include "time/time_format.h"
#include "ui/builders.h"
#include "ui/controls/scroll_view.h"
#include "ui/norvald_estilo.h"
#include "ui/norvald_relevo.h"
#include "ui/style.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <ctime>
#include <format>
#include <wayland-client-protocol.h>

namespace e = norvald::estilo;
namespace r = norvald::relevo;

namespace norvald::ilha {

  namespace {
    constexpr float kLado = 380.0F;    // Agenda e Hoje; as tarefas ficam com o resto
    constexpr float kRecheioMes = 12.0F;
    constexpr float kVaoMes = 2.0F;
    constexpr float kDia = 33.0F;
    constexpr float kPonto = 4.0F;
    constexpr float kMargemPagina = 18.0F; // recheio das três colunas: 18 em volta, como no protótipo
    constexpr std::size_t kMaxAvisos = 30;
    constexpr std::size_t kMaxCartas = 3;

    std::unique_ptr<Label> grande(std::string texto, float corpo, float s, Label** out = nullptr) {
      return ui::label({
          .out = out,
          .text = std::move(texto),
          .fontSize = corpo * s,
          .fontWeight = FontWeight::Normal,
          .fontFamily = std::string(e::kLetraTitulo),
          .color = e::tinta(),
          .maxLines = 1,
          .ellipsize = TextEllipsize::End,
      });
    }

    std::unique_ptr<Label> titulo(std::string texto, float s, Label** out = nullptr) {
      return ui::label({
          .out = out,
          .text = std::move(texto),
          .fontSize = 14.0F * s,
          .color = e::tintaCalma(),
          .maxLines = 1,
          .flexGrow = 1.0F,
      });
    }

    std::unique_ptr<Button> pequeno(std::string texto, float s, std::function<void()> aoClicar, Button** out = nullptr) {
      return ui::button({
          .out = out,
          .text = std::move(texto),
          .fontSize = 12.5F * s,
          .minHeight = 26.0F * s,
          .maxHeight = 26.0F * s,
          .paddingV = 0.0F,
          .paddingH = 12.0F * s,
          .onClick = std::move(aoClicar),
      });
    }

    std::unique_ptr<Button> redondo(std::string glifo, std::string dica, float s, std::function<void()> aoClicar) {
      return ui::button({
          .glyph = std::move(glifo),
          .glyphSize = 15.0F * s,
          .tooltip = std::move(dica),
          .minWidth = 30.0F * s,
          .minHeight = 30.0F * s,
          .padding = 0.0F,
          .onClick = std::move(aoClicar),
      });
    }

    // o número cavado ao lado do nome da seção
    std::unique_ptr<Flex> conta(float s, Label** out, Flex** caixa) {
      auto f = ui::row(
          {.out = caixa,
           .align = FlexAlign::Center,
           .justify = FlexJustify::Center,
           .paddingH = 7.0F * s,
           .minWidth = 22.0F * s,
           .minHeight = 22.0F * s},
          ui::label({.out = out, .fontSize = 12.0F * s, .color = e::tinta(), .maxLines = 1})
      );
      r::poco(*f, 11.0F * s, 0.5F);
      return f;
    }

    std::unique_ptr<ScrollView> rolagem(float s, ScrollView** out) {
      return ui::scrollView({
          .out = out,
          .contentScale = s,
          .scrollbarVisible = false,
          .viewportPaddingH = 0.0F,
          .viewportPaddingV = 6.0F * s,
          .fillWidth = true,
          .height = 0.0F,
          .flexGrow = 1.0F,
          .configure = [](ScrollView& v) { v.clearFill(); v.clearBorder(); },
      });
    }

    void abrirApp(const std::string& app, const std::string& oque = {}) {
      LeituraDosApps::abrir(app, oque);
      DeferredCall::callLater([] { PanelManager::instance().closePanel(); });
    }

    std::string isoDe(const calendar_view::Date& d) {
      return std::format("{:04}-{:02}-{:02}", d.year, d.month + 1, d.day);
    }

    std::string quando(const Notification& n) {
      return n.receivedWallClock.has_value() ? formatTimeAgo(*n.receivedWallClock) : formatElapsedSince(n.receivedTime);
    }
  } // namespace

  Pagina::Pagina(const ControlCenterServices& servicos)
      : m_svc(servicos), m_apps([this] {
          m_appsSujos = true;
          PanelManager::instance().refresh();
        }) {}

  std::unique_ptr<Flex> Pagina::create() {
    const float s = contentScale();
    if (m_svc.calendar != nullptr && !m_ouvindo) {
      m_ouvindo = true;
      (void)m_svc.calendar->addChangeCallback([this] {
        m_mesSujo = true;
        PanelManager::instance().refresh();
      });
    }
    irParaHoje();
    m_avisosSujos = true;
    m_appsSujos = true;
    return ui::row({.out = &m_raiz, .align = FlexAlign::Stretch, .gap = kVao * s}, agenda(s), tarefas(s), hoje(s));
  }

  std::unique_ptr<Flex> Pagina::agenda(float s) {
    auto c = ui::column({.out = &m_colAgenda});
    coluna(*c, s);
    c->setPadding(kMargemPagina * s);
    c->addChild(
        ui::row(
            {.align = FlexAlign::Center, .gap = 8.0F * s, .minHeight = 26.0F * s}, titulo("Agenda", s),
            etiqueta("", s, &m_semana), etiqueta("", s, &m_numeroDaSemana)
        )
    );
    c->addChild(grande("", kGrande, s, &m_data));
    c->addChild(ui::label({
        .out = &m_hora,
        .fontSize = 21.0F * s,
        .fontWeight = FontWeight::Normal,
        .fontFamily = std::string(e::kLetraTitulo),
        .color = e::tintaFraca(),
        .maxLines = 1,
    }));

    auto prox = ui::button({
        .out = &m_proximo,
        .contentAlign = ButtonContentAlign::Start,
        .minHeight = 54.0F * s,
        .paddingV = 8.0F * s,
        .paddingH = 18.0F * s,
        .radius = 26.0F * s,
        .onClick = [this] { irParaHoje(); PanelManager::instance().refresh(); },
    });
    prox->addChild(
        ui::column(
            {.align = FlexAlign::Stretch, .gap = 1.0F * s, .width = 0.0F, .flexGrow = 1.0F},
            ui::label(
                {.out = &m_proximoQuando, .fontSize = 12.0F * s, .color = e::tintaCalma(), .maxLines = 1}
            ),
            grande("", 17.0F, s, &m_proximoNome)
        )
    );
    prox->addChild(ui::row({.align = FlexAlign::Center}, circulo("chevron-right", false, s * 0.78F)));
    c->addChild(vao(14.0F * s));
    c->addChild(std::move(prox));

    c->addChild(ui::column({.flexGrow = 1.0F}));
    c->addChild(
        ui::row(
            {.align = FlexAlign::Center, .gap = 10.0F * s},
            ui::label({
                .out = &m_mes,
                .fontSize = 14.0F * s,
                .fontWeight = FontWeight::Medium,
                .color = e::tinta(),
                .maxLines = 1,
                .flexGrow = 1.0F,
            }),
            redondo("chevron-left", "Mês anterior", s, [this] { escolher(m_escolhido, -1); }),
            redondo("chevron-right", "Próximo mês", s, [this] { escolher(m_escolhido, 1); })
        )
    );
    c->addChild(vao(12.0F * s));
    auto poco = ui::column({
        .out = &m_pocoDoMes,
        .align = FlexAlign::Stretch,
        .padding = kRecheioMes * s,
    });
    r::poco(*poco, 20.0F * s);
    poco->addChild(ui::column({.out = &m_grade, .align = FlexAlign::Stretch, .gap = kVaoMes * s}));
    c->addChild(std::move(poco));
    return c;
  }

  std::unique_ptr<Flex> Pagina::tarefas(float s) {
    auto c = ui::column({.flexGrow = 1.0F});
    coluna(*c, s);
    c->setPadding(kMargemPagina * s);
    c->addChild(cabeca(m_topoTarefas, "Tarefas", s, kGrande));
    m_topoTarefas.topo->addChild(pequeno("Abrir", s, [] { abrirApp("norvald-tarefas"); }));
    dizer(m_topoTarefas, "Esta semana", "");
    c->addChild(vao(14.0F * s));
    c->addChild(rolagem(s, &m_listaTarefas));

    c->addChild(vao(12.0F * s));
    c->addChild(
        ui::row(
            {.align = FlexAlign::Center, .gap = 9.0F * s, .minHeight = 26.0F * s},
            secao("E-mail", s), conta(s, &m_quantasCartas, &m_contaCartas), ui::row({.flexGrow = 1.0F}),
            pequeno("Abrir", s, [] { abrirApp("norvald-email"); })
        )
    );
    c->addChild(vao(10.0F * s));
    c->addChild(ui::column({.out = &m_cartas, .align = FlexAlign::Stretch, .gap = 10.0F * s}));
    return c;
  }

  std::unique_ptr<Flex> Pagina::hoje(float s) {
    auto c = ui::column({.out = &m_colHoje});
    coluna(*c, s);
    c->setPadding(kMargemPagina * s);
    c->addChild(
        ui::row(
            {.align = FlexAlign::Center, .gap = 8.0F * s, .minHeight = 26.0F * s}, titulo("Hoje", s, &m_diaEscolhido),
            pequeno("Voltar a hoje", s, [this] { irParaHoje(); PanelManager::instance().refresh(); }, &m_voltar),
            pequeno("Abrir", s, [this] { abrirApp("norvald-agenda", isoDe(m_escolhido)); })
        )
    );
    c->addChild(vao(12.0F * s));
    auto poco = ui::column({.align = FlexAlign::Stretch, .padding = 14.0F * s, .height = 0.0F, .flexGrow = 1.0F});
    r::poco(*poco, 20.0F * s);
    poco->addChild(ui::scrollView({
        .out = &m_eventos,
        .contentScale = s,
        .scrollbarVisible = false,
        .viewportPaddingH = 0.0F,
        .viewportPaddingV = 0.0F,
        .fillWidth = true,
        .fillHeight = true,
        .flexGrow = 1.0F,
        .configure = [](ScrollView& v) { v.clearFill(); v.clearBorder(); },
    }));
    c->addChild(std::move(poco));
    c->addChild(vao(16.0F * s));
    c->addChild(
        ui::row(
            {.align = FlexAlign::Center, .gap = 9.0F * s, .minHeight = 26.0F * s},
            secao("Avisos", s), conta(s, &m_quantosAvisos, &m_contaAvisos), ui::row({.flexGrow = 1.0F}),
            pequeno("Limpar", s, [this] {
              if (m_svc.notifications != nullptr) {
                m_svc.notifications->clearHistory();
              }
              PanelManager::instance().refresh();
            }, &m_limpar)
        )
    );
    c->addChild(ui::scrollView({
        .out = &m_avisos,
        .contentScale = s,
        .scrollbarVisible = false,
        .viewportPaddingH = 0.0F,
        .viewportPaddingV = 6.0F * s,
        .fillWidth = true,
        .height = 0.0F,
        .flexGrow = 1.25F,
        .configure = [](ScrollView& v) { v.clearFill(); v.clearBorder(); },
    }));
    return c;
  }

  void Pagina::setActive(bool active) {
    if (!active) {
      m_minuto.stop();
      return;
    }
    // ao abrir, pergunta de novo: o que está na tela é da última vez, e o celular também mexe nisso
    m_apps.assentar();
    m_apps.atualizar();
    m_appsSujos = true;
    const auto agora = std::chrono::steady_clock::now();
    if (m_svc.calendar != nullptr && agora - m_agendaPedida > std::chrono::minutes{1}) {
      m_agendaPedida = agora;
      m_svc.calendar->requestRefresh();
    }
    if (!m_minuto.active()) {
      m_minuto.startRepeating(std::chrono::minutes{1}, [this] {
        m_mesSujo = true;
        m_avisosSujos = true;
        m_appsSujos = true;
        m_apps.atualizar();
        PanelManager::instance().refresh();
      });
    }
  }

  void Pagina::onClose() {
    m_minuto.stop();
    m_estadoDosEventos = {};
    m_raiz = m_colAgenda = m_colHoje = m_pocoDoMes = m_grade = nullptr;
    m_semana = m_numeroDaSemana = m_data = m_hora = m_proximoQuando = m_proximoNome = m_mes = nullptr;
    m_diaEscolhido = m_quantosAvisos = nullptr;
    m_contaAvisos = nullptr;
    m_proximo = m_voltar = m_limpar = nullptr;
    m_eventos = m_avisos = m_listaTarefas = nullptr;
    m_topoTarefas = {};
    m_quantasCartas = nullptr;
    m_contaCartas = m_cartas = nullptr;
  }

  void Pagina::irParaHoje() {
    m_escolhido = calendar_view::stateForOffset(0).current;
    m_mesesAdiante = 0;
    m_mesSujo = true;
  }

  void Pagina::escolher(calendar_view::Date dia, int mudaMes) {
    m_escolhido = dia;
    m_mesesAdiante += mudaMes;
    m_mesSujo = true;
    PanelManager::instance().refresh();
  }

  void Pagina::horaEData() {
    if (m_hora == nullptr) {
      return;
    }
    m_hora->setText(formatLocalTime("%H:%M"));
    m_data->setText(formatLocalTime("%d/%m"));
    m_semana->setText(formatLocalTime("%a"));
    m_numeroDaSemana->setText("semana " + formatLocalTime("%V"));

    const CalendarEvent* proximo = nullptr;
    const auto agora = std::chrono::system_clock::now();
    if (m_svc.calendar != nullptr) {
      for (const auto& ev : m_svc.calendar->snapshot().events) {
        if (!ev.allDay && !ev.declined && ev.start > agora && (proximo == nullptr || ev.start < proximo->start)) {
          proximo = &ev;
        }
      }
    }
    const bool perto = proximo != nullptr && proximo->start - agora < std::chrono::hours{24};
    if (perto) {
      const auto quandoE = std::chrono::system_clock::to_time_t(proximo->start);
      m_proximoQuando->setText("A seguir, às " + formatLocalUnixTime(quandoE, "%H:%M"));
      m_proximoNome->setText(proximo->title);
    } else {
      m_proximoQuando->setText("A seguir");
      m_proximoNome->setText(agendaMuda() ? "A Agenda não respondeu" : "Nada marcado");
    }
  }

  void Pagina::doUpdate(Renderer&) {
    horaEData();
    const int hoje = calendar_view::dateKey(calendar_view::stateForOffset(0).current);
    if (hoje != m_hojeDesenhado) {
      if (m_hojeDesenhado != 0 && calendar_view::dateKey(m_escolhido) == m_hojeDesenhado) {
        irParaHoje(); // virou o dia com a ilha aberta
      }
      m_mesSujo = true;
    }
    if (m_svc.notifications != nullptr && m_svc.notifications->changeSerial() != m_serieDosAvisos) {
      m_avisosSujos = true;
    }
  }

  void Pagina::doLayout(Renderer& renderer, float largura, float altura) {
    if (m_raiz == nullptr) {
      return;
    }
    const float s = contentScale();
    for (Flex* lado : {m_colAgenda, m_colHoje}) {
      lado->setMinWidth(kLado * s);
      lado->setMaxWidth(kLado * s);
    }
    if (m_mesSujo) {
      refazerMes();
    }
    m_raiz->setSize(largura, altura);
    m_raiz->layout(renderer);
    bool denovo = false;
    if (m_mesSujo) { // a lista quebra linha pela largura que a área acabou de ganhar
      m_mesSujo = false;
      refazerEventos();
      denovo = true;
    }
    if (m_avisosSujos) {
      m_avisosSujos = false;
      refazerAvisos();
      denovo = true;
    }
    if (m_appsSujos) {
      m_appsSujos = false;
      refazerTarefas();
      refazerCorreio();
      denovo = true;
    }
    if (denovo) {
      m_raiz->layout(renderer);
    }
    calendar_view::layoutEventLinkOverlays(m_estadoDosEventos);
  }

  void Pagina::refazerMes() {
    const float s = contentScale();
    const float largura = (kLado - 2.0F * kMargemPagina - 2.0F * kRecheioMes) * s;
    m_hojeDesenhado = calendar_view::dateKey(calendar_view::stateForOffset(0).current);
    calendar_view::rebuildMonth({
        .grid = *m_grade,
        .monthLabel = *m_mes,
        .snapshot = m_svc.calendar != nullptr ? &m_svc.calendar->snapshot() : nullptr,
        .selected = m_escolhido,
        .monthOffset = m_mesesAdiante,
        .narrowWeekdays = true,
        .scale = s,
        .layout =
            {.width = largura,
             .weekdayHeight = 20.0F * s,
             .dayCellHeight = (kDia + kPonto + 1.0F) * s,
             .dayButtonSize = kDia * s,
             .gap = kVaoMes * s,
             .dotDiameter = kPonto * s,
             .dotGap = 1.0F * s},
        .onDateSelected = [this](calendar_view::Date dia, int mudaMes) { escolher(dia, mudaMes); },
    });
    const auto mostrado = calendar_view::stateForOffset(m_mesesAdiante);
    m_mes->setText(mesPorExtenso(mostrado.displayMonth, mostrado.displayYear));
  }

  void Pagina::refazerEventos() {
    if (m_eventos == nullptr || m_svc.config == nullptr) {
      return;
    }
    const auto& cfg = m_svc.config->config();
    const auto& aba = cfg.controlCenter.calendarTab;
    const bool ehHoje = m_escolhido == calendar_view::stateForOffset(0).current;
    calendar_view::rebuildEventList({
        .scroll = *m_eventos,
        .title = m_diaEscolhido,
        .snapshot = m_svc.calendar != nullptr ? &m_svc.calendar->snapshot() : nullptr,
        .selected = m_escolhido,
        .scale = contentScale(),
        .showEventsLocation = aba.showEventsLocation,
        .dateFormat = "%A, %d",
        .timeFormat = cfg.calendar.eventTimeFormat,
        .state = &m_estadoDosEventos,
        .platform = m_svc.platform,
        .hidePastEvents = aba.hidePastEvents,
        .pastEventsThresholdMinutes = aba.pastEventsThresholdMinutes,
        .onToggleHiddenPast =
            [this] {
              m_mesSujo = true;
              PanelManager::instance().refresh();
            },
        .requestRedraw = [] { PanelManager::instance().requestRedraw(); },
    });
    if (ehHoje) {
      m_diaEscolhido->setText("Hoje");
    }
    m_voltar->setVisible(!ehHoje || m_mesesAdiante != 0);
  }

  void Pagina::refazerAvisos() {
    if (m_avisos == nullptr || m_svc.notifications == nullptr) {
      return;
    }
    const float s = contentScale();
    const auto& historico = m_svc.notifications->history();
    m_serieDosAvisos = m_svc.notifications->changeSerial();
    m_quantosAvisos->setText(std::to_string(historico.size()));
    m_contaAvisos->setVisible(!historico.empty());
    m_limpar->setVisible(!historico.empty());

    Flex* lista = m_avisos->content();
    lista->setDirection(FlexDirection::Vertical);
    lista->setAlign(FlexAlign::Stretch);
    lista->setGap(12.0F * s);
    lista->clearChildren();
    if (historico.empty()) {
      lista->addChild(vazio("Nenhum aviso.", s));
      return;
    }
    std::size_t quantos = 0;
    for (auto it = historico.rbegin(); it != historico.rend() && quantos < kMaxAvisos; ++it, ++quantos) {
      const Notification& n = it->notification;
      auto b = ui::button({
          .contentAlign = ButtonContentAlign::Start,
          .minHeight = 58.0F * s,
          .paddingV = 9.0F * s,
          .paddingH = 14.0F * s,
          .radius = 16.0F * s,
          .onClick = [this, id = n.id] { abrirAviso(id); },
          .onRightClick =
              [this, id = n.id] {
                m_svc.notifications->removeHistoryEntry(id, CloseReason::Dismissed);
                PanelManager::instance().refresh();
              },
      });
      const bool urgente = n.urgency == Urgency::Critical;
      b->addChild(
          ui::column(
              {.align = FlexAlign::Stretch, .gap = 2.0F * s, .width = 0.0F, .flexGrow = 1.0F},
              ui::row(
                  {.align = FlexAlign::Center, .gap = 7.0F * s},
                  ui::box({
                      .fill = colorSpecFromRole(urgente ? ColorRole::Error : ColorRole::Primary),
                      .radius = 3.0F * s,
                      .width = 6.0F * s,
                      .height = 6.0F * s,
                      .visible = !it->seen,
                  }),
                  ui::label({
                      .text = n.appName,
                      .fontSize = 12.0F * s,
                      .color = e::tintaCalma(),
                      .maxLines = 1,
                      .ellipsize = TextEllipsize::End,
                      .flexGrow = 1.0F,
                  }),
                  ui::label({.text = quando(n), .fontSize = 12.0F * s, .color = e::tintaCalma(), .maxLines = 1})
              ),
              ui::label({
                  .text = n.summary,
                  .fontSize = 13.5F * s,
                  .color = e::tinta(),
                  .maxLines = 1,
                  .ellipsize = TextEllipsize::End,
              }),
              ui::label({
                  .text = n.body,
                  .fontSize = 12.5F * s,
                  .color = e::tintaCalma(),
                  .maxLines = 1,
                  .ellipsize = TextEllipsize::End,
                  .visible = !n.body.empty(),
              })
          )
      );
      lista->addChild(std::move(b));
    }
  }

  bool Pagina::agendaMuda() const {
    if (m_svc.calendar == nullptr || m_svc.config == nullptr) {
      return false;
    }
    return std::ranges::any_of(m_svc.config->config().calendar.accounts, [this](const CalendarConfig::Account& a) {
      return a.type == "norvald" && m_svc.calendar->accountStatus(a).failure.has_value();
    });
  }

  void Pagina::refazerTarefas() {
    if (m_listaTarefas == nullptr) {
      return;
    }
    const float s = contentScale();
    const auto& tarefas = m_apps.tarefas();
    const std::string hoje = hojeIso();
    Flex* lista = m_listaTarefas->content();
    lista->setDirection(FlexDirection::Vertical);
    lista->setAlign(FlexAlign::Stretch);
    lista->setGap(10.0F * s);
    lista->clearChildren();
    if (!tarefas.certo) {
      const bool primeira = tarefas.erro.empty();
      dizer(m_topoTarefas, "Esta semana", primeira ? "Lendo as tarefas" : "Sem resposta");
      lista->addChild(vazio(primeira ? "Um instante." : tarefas.erro, s));
      return;
    }
    dizer(m_topoTarefas, "Esta semana", m_apps.recado().empty() ? resumoDasTarefas(tarefas.todas, hoje) : m_apps.recado());
    if (tarefas.todas.empty()) {
      lista->addChild(vazio("Nenhuma tarefa aberta.", s));
      return;
    }
    using enum Quando;
    for (const Quando grupo : {Atrasada, Hoje, Semana, Depois, SemData, Feita}) {
      std::vector<const Tarefa*> daqui;
      for (const auto& t : tarefas.todas) {
        if (norvald::ilha::quando(t, hoje) == grupo) {
          daqui.push_back(&t);
        }
      }
      if (daqui.empty()) {
        continue;
      }
      std::ranges::stable_sort(daqui, {}, &Tarefa::dia);
      const auto abertas =
          grupo == Feita ? std::ssize(daqui) : std::ranges::count_if(daqui, [](const Tarefa* t) { return !t->feita; });
      lista->addChild(secao(std::format("{}  {}", nomeDe(grupo), abertas), s));
      for (const auto* t : daqui) {
        Linha l;
        auto b = linha(
            l, "check", t->titulo.empty() ? "Sem título" : t->titulo, "", s,
            [this, id = t->id, feita = t->feita] { m_apps.concluir(id, !feita); }
        );
        b->setOnRightClick([] { abrirApp("norvald-tarefas"); });
        acender(*l.circulo, l.glifo, t->feita);
        l.glifo->setVisible(t->feita);
        if (t->feita) {
          l.nome->setColor(e::tintaFraca());
        }
        if (const auto dia = diaDito(t->dia, hoje); !dia.empty() && !t->feita && grupo != Hoje) {
          l.valor->setText(dia);
          l.valor->setVisible(true);
          if (grupo == Atrasada) {
            l.valor->setColor(colorSpecFromRole(ColorRole::Error));
          }
        }
        lista->addChild(std::move(b));
      }
    }
  }

  void Pagina::refazerCorreio() {
    if (m_cartas == nullptr) {
      return;
    }
    const float s = contentScale();
    const auto& correio = m_apps.correio();
    m_quantasCartas->setText(std::to_string(correio.naoLidas));
    m_contaCartas->setVisible(correio.naoLidas > 0);
    m_cartas->clearChildren();
    if (!correio.certo) {
      m_cartas->addChild(vazio("O E-mail ainda não disse nada.", s));
      return;
    }
    if (correio.naoLidas == 0) {
      m_cartas->addChild(vazio("Tudo lido.", s));
      return;
    }
    const std::string hoje = hojeIso();
    for (std::size_t i = 0; i < std::min(correio.ultimas.size(), kMaxCartas); ++i) {
      const Carta& c = correio.ultimas[i];
      Linha l;
      auto b = linha(
          l, "mail", c.de.empty() ? "Sem remetente" : c.de, c.assunto.empty() ? "Sem assunto" : c.assunto, s,
          [chave = c.chave] { abrirApp("norvald-email", "correio:" + chave); }
      );
      const bool deHoje = formatLocalUnixTime(c.data, "%Y-%m-%d") == hoje;
      l.valor->setText(formatLocalUnixTime(c.data, deHoje ? "%H:%M" : "%d/%m"));
      l.valor->setVisible(true);
      m_cartas->addChild(std::move(b));
    }
  }

  void Pagina::abrirAviso(std::uint32_t id) {
    // Aviso ainda vivo volta para a janela de onde veio; os que o app já soltou abrem a página de avisos.
    const auto* entrada = m_svc.notifications->findHistoryEntry(id);
    if (entrada != nullptr && m_svc.notifications->hasPendingDBusClose(id)
        && std::ranges::contains(entrada->notification.actions, "default")) {
      const std::string senha =
          m_svc.platform != nullptr ? m_svc.platform->requestActivationToken(m_svc.platform->lastPointerSurface()) : "";
      if (m_svc.notifications->invokeAction(id, "default", senha, true)) {
        DeferredCall::callLater([] { PanelManager::instance().closePanel(); });
        return;
      }
    }
    DeferredCall::callLater([] {
      PanelManager::instance().showPanel("control-center", PanelOpenRequest{.context = "notifications"});
    });
  }

} // namespace norvald::ilha
