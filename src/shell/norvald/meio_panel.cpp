#include "shell/norvald/meio_panel.h"

#include "calendar/calendar_service.h"
#include "config/config_service.h"
#include "core/deferred_call.h"
#include "net/url_open.h"
#include "notification/notification_manager.h"
#include "shell/norvald/acabamento.h"
#include "shell/norvald/agenda_abrir.h"
#include "shell/norvald/esqueleto.h"
#include "shell/norvald/google_tarefas.h"
#include "shell/norvald/tarefas_janela.h"
#include "shell/norvald/padroes.h"
#include "shell/norvald/muninn_notas.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/panel/panel_manager.h"
#include "system/weather_service.h"
#include "compositors/compositor_platform.h"
#include "compositors/workspace_backend.h"
#include "shell/norvald/aro_espaco.h"
#include "shell/norvald/espacos_nomes.h"
#include "shell/norvald/espacos_panel.h"
#include "shell/norvald/clima_ficha.h"
#include "shell/norvald/espacos_miniatura.h"
#include "shell/norvald/ilha_controle.h"
#include "shell/norvald/rapido_panel.h"
#include "ui/controls/image.h"
#include "shell/norvald/norvald_paletas.h"
#include "ui/builders.h"
#include "ui/controls/input.h"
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
  constexpr float kAlturaTopo = 156.0F; // 22/12 (v4): título "Espaços de trabalho" + miniatura + nome (eram 100)
  constexpr float kAlturaAbas = 44.0F;  // Dia | Sistema
  constexpr float kAltura = 764.0F;     // abas (44) + faixa (156) + vãos + colunas (548), cada uma no seu vidro
  constexpr float kAlturaMinima = 520.0F;
  constexpr float kReservaTopo = 56.0F; // ilha e o vão até o painel
  constexpr float kReservaDock = 92.0F; // dock (83) e um vão
  constexpr int kPorLinha = 4;          // cartões de espaço por fileira; passou disso, a faixa rola (até 16 espaços)
  constexpr float kIconeMini = 20.0F;
  constexpr float kLarguraAgenda = 300.0F;
  constexpr float kPadV = 14.0F;
  constexpr float kPadH = 16.0F;
  constexpr float kCelula = 38.0F; // (300 - 2×16) / 7, arredondado para baixo

  constexpr std::array<const char*, 7> kDiaLongo = {"domingo",      "segunda-feira", "terça-feira", "quarta-feira",
                                                    "quinta-feira", "sexta-feira",   "sábado"};
  constexpr std::array<const char*, 7> kDiaCurto = {"dom.", "seg.", "ter.", "qua.", "qui.", "sex.", "sáb."};
  constexpr std::array<const char*, 7> kLetra = {"D", "S", "T", "Q", "Q", "S", "S"};
  constexpr std::array<const char*, 12> kMes = {"janeiro", "fevereiro", "março",    "abril",   "maio",     "junho",
                                                "julho",   "agosto",    "setembro", "outubro", "novembro", "dezembro"};

  // 22/12/2026: estado vazio com glifo apagado (24 px, tinta3) acima do texto, centralizado; era só uma linha solta
  std::unique_ptr<Flex> vazioComGlifo(const char* glifo, const std::string& texto, float s) {
    return ui::column({.align = FlexAlign::Center, .gap = e::rGrupo * s, .padding = e::rCartao * s},
                      ui::glyph({.glyph = glifo, .glyphSize = e::iDestaque * s, .color = e::tinta3()}),
                      ui::label({.text = texto, .fontSize = e::tCorpo * s, .color = e::tinta3()}));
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

  int diasNoMes(int ano, int mes0) {
    std::tm t{};
    t.tm_year = ano - 1900;
    t.tm_mon = mes0 + 1;
    t.tm_mday = 0; // dia 0 do mês seguinte = último dia deste
    t.tm_hour = 12;
    std::mktime(&t);
    return t.tm_mday;
  }

  int diaDaSemana(int ano, int mes0, int dia) {
    std::tm t{};
    t.tm_year = ano - 1900;
    t.tm_mon = mes0;
    t.tm_mday = dia;
    t.tm_hour = 12;
    std::mktime(&t);
    return t.tm_wday;
  }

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
    return ui::button({.text = texto, .fontSize = e::tLegenda * s, .customPalette = norvald::paletas::botao(principal),
                       .paddingV = e::rGrupo * s, .paddingH = e::rGrupo * s, .radius = 9 * s, .onClick = std::move(f)});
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
                                 .customPalette = norvald::paletas::botao(m_pagina == p),
                                 .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s, .radius = e::raioControle * s,
                                 .onClick = [this, p] { depois([this, p] { irPara(p); }); }}));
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
  const auto* saida = m_svc.platform != nullptr
                          ? m_svc.platform->findOutputByWl(norvald::IlhaControle::instancia().saida()) : nullptr;
  if (saida == nullptr || saida->effectiveLogicalHeight() <= 0) return cheia;
  const bool dockFixo = m_svc.config == nullptr
      || (m_svc.config->config().dock.enabled && m_svc.config->config().dock.reservaDeFato());
  const float embaixo = dockFixo ? kReservaDock : e::rBloco;
  const float livre = static_cast<float>(saida->effectiveLogicalHeight()) - scaled(kReservaTopo + embaixo);
  return std::clamp(livre, scaled(kAlturaMinima), cheia);
}

std::unique_ptr<Flex> NorvaldMeioPanel::coluna(float largura) {
  const float s = contentScale();
  auto col = ui::column({.align = FlexAlign::Stretch, .gap = 0.0F, .paddingV = kPadV * s, .paddingH = kPadH * s,
                         .fillHeight = true});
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
                          ui::label({.text = titulo, .fontSize = e::tSubtitulo * s, .fontWeight = FontWeight::SemiBold,
                                     .color = e::tinta(), .maxLines = 1}));
  if (!sub.empty()) {
    texto->addChild(ui::label({.text = sub, .fontSize = e::tLegenda * s, .color = e::tinta3(), .maxLines = 2}));
  }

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
  auto cartao = ui::column({.align = FlexAlign::Stretch, .gap = e::rBloco * s, .paddingV = e::rBloco * s, .paddingH = e::rBloco * s,
                            .fill = e::fio(0.055F, 0.07F), .radius = 14 * s,
                            .border = e::fio(0.07F, 0.08F)},
                           std::move(linha));

  // .acoes: o primeiro botão é o principal
  if (n.actions.size() >= 2) {
    auto acoes = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s});
    for (std::size_t i = 0; i + 1 < n.actions.size() && i < kMaxNotificationActions; i += 2) {
      const std::string chave = n.actions[i];
      if (chave == "default") {
        continue; // a ação padrão é o clique no aviso, não um botão
      }
      acoes->addChild(botaoPequeno(n.actions[i + 1], acoes->children().empty(), s, [this, id, chave] {
        depois([this, id, chave] {
          (void)m_svc.notifications->invokeAction(id, chave);
          m_avisosSujos = true;
          pedirRedesenho();
        });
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

  m_avisosMostrados = historico.size();
  m_avisoTopo = historico.empty() ? 0 : historico.back().notification.id;
  m_avisosSujos = false;
}

// ── Tarefas ────────────────────────────────────────────────────────────────────

std::string NorvaldMeioPanel::listaParaNova() const {
  if (!m_filtro.empty()) {
    return m_filtro;
  }
  return m_tarefas != nullptr && !m_tarefas->listas().empty() ? m_tarefas->listas().front().id : std::string{};
}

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

  const auto separadas = norvald::muninn::separar(t.notas);
  auto texto = ui::column({.align = FlexAlign::Stretch, .gap = 1 * s, .flexGrow = 1.0F},
                          ui::label({.text = t.titulo, .fontSize = e::tCorpo * s, .color = t.feita ? e::tinta3() : e::tinta(),
                                     .maxLines = 2}));
  if (!sub.empty()) {
    texto->addChild(ui::label({.text = sub, .fontSize = e::tLegenda * s,
                               .color = atrasada ? e::porModo(e::rgb(0xe08a7a), e::rgb(0x701f17)) : e::tinta3(), .maxLines = 1}));
  }

  const std::string listaId = t.listaId;
  const std::string id = t.id;
  if (m_aberta == id) {
    // notas: só o texto humano; os metadados do Muninn voltam intactos ao salvar
    texto->addChild(ui::input({.value = m_rascunho,
                               .placeholder = "Notas da tarefa",
                               .fontSize = e::tLegenda * s,
                               .height = 90 * s,
                               .onChange = [this](const std::string& v) { m_rascunho = v; },
                               .configure = [](Input& in) { in.setMultiline(true); }}));
    const std::vector<std::string> meta = separadas.meta;
    texto->addChild(ui::row(
        {.gap = e::rGrupo * s},
        botaoPequeno("Salvar notas", true, s,
                     [this, listaId, id, meta] {
                       const std::string notas = norvald::muninn::juntar(m_rascunho, meta);
                       depois([this, listaId, id, notas] {
                         m_aberta.clear();
                         m_tarefasSujas = true;
                         m_tarefas->trocarNotas(listaId, id, notas);
                       });
                     }),
        botaoPequeno("Fechar", false, s, [this] {
          depois([this] {
            m_aberta.clear();
            m_tarefasSujas = true;
            pedirRedesenho();
          });
        })
    ));
  }

  // .tf .cx: quadradinho de 16, raio 5, borda 1,5 tinta3; feita = musgo cheio
  auto caixa = ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center,
                        .fill = t.feita ? e::destaque() : e::transparente(),
                        .radius = 5 * s, .border = t.feita ? e::transparente() : e::tinta3(),
                        .borderWidth = 1.5F * s, .width = 16 * s, .height = 16 * s});
  if (t.feita) {
    caixa->addChild(ui::glyph({.glyph = "check", .glyphSize = e::iTexto * s, .color = e::sobreDestaque()}));
  }
  const bool feita = t.feita;
  // a área de clique não mede o filho: tamanho explícito (14/12, a grade de apps se amontoava por isso)
  auto marcar = ui::inputArea({.enabled = !id.empty(),
                               .width = 16 * s,
                               .height = 16 * s,
                               .onClick = [this, listaId, id, feita](const InputArea::PointerData&) {
                                 depois([this, listaId, id, feita] { m_tarefas->concluir(listaId, id, !feita); });
                               }},
                              std::move(caixa));

  const std::string notasHumanas = separadas.texto;
  auto linha = ui::row(
      {.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = e::rGrupo * s, .paddingH = e::rColado * s},
      std::move(marcar), std::move(texto),
      ui::button({.glyph = "notes", .glyphSize = e::iTexto * s, .customPalette = norvald::paletas::icone(),
                  .tooltip = std::string(notasHumanas.empty() ? "Notas" : notasHumanas), .radius = 7 * s,
                  .width = 24 * s, .height = 24 * s, .onClick = [this, id, notasHumanas] {
                    depois([this, id, notasHumanas] {
                      m_aberta = m_aberta == id ? std::string{} : id;
                      m_rascunho = notasHumanas;
                      m_tarefasSujas = true;
                      pedirRedesenho();
                    });
                  }})
  );
  // .tf: linha fina embaixo de cada tarefa
  return ui::column({.align = FlexAlign::Stretch, .gap = 0.0F}, std::move(linha),
                    ui::separator({.color = e::linha(), .thickness = 1.0F, .spacing = 0.0F}));
}

void NorvaldMeioPanel::refazerTarefas() {
  if (m_rolaTarefas == nullptr || m_tarefas == nullptr) {
    return;
  }
  const float s = contentScale();
  Flex* lista = m_rolaTarefas->content();
  lista->clearChildren();
  lista->setAlign(FlexAlign::Stretch);
  lista->setGap(0.0F);

  // o link do filtro: "Todas" ou o nome da lista (no protótipo, "Só de Exemplo")
  std::string nomeFiltro = "Todas";
  for (const auto& l : m_tarefas->listas()) {
    if (l.id == m_filtro) {
      nomeFiltro = "Só de " + l.nome;
    }
  }
  if (m_cabTarefas != nullptr && m_cabTarefas->children().size() >= 2) {
    if (auto* b = dynamic_cast<Button*>(m_cabTarefas->children()[1].get()); b != nullptr) {
      b->setText(nomeFiltro);
    }
  }

  std::vector<const norvald::Tarefa*> visiveis;
  for (const auto& t : m_tarefas->tarefas()) {
    if (m_filtro.empty() || t.listaId == m_filtro) {
      visiveis.push_back(&t);
    }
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

void NorvaldMeioPanel::refazerAgenda() {
  if (m_colAgenda == nullptr) {
    return;
  }
  const float s = contentScale();
  m_colAgenda->clearChildren();

  const std::tm hoje = agora();
  // mês visto = mês atual + desvio dos botões ‹ ›
  int mes0 = hoje.tm_mon + m_mesDesvio;
  int ano = hoje.tm_year + 1900 + static_cast<int>(std::floor(mes0 / 12.0));
  mes0 = ((mes0 % 12) + 12) % 12;
  const bool mesAtual = m_mesDesvio == 0;
  const int diaSel = m_diaSel > 0 ? m_diaSel : (mesAtual ? hoje.tm_mday : 1);

  // eventos por dia (ano, mês, dia) da agenda do Google
  std::map<std::tuple<int, int, int>, std::vector<const CalendarEvent*>> porDia;
  if (m_svc.calendar != nullptr && m_svc.calendar->hasData()) {
    for (const auto& ev : m_svc.calendar->snapshot().events) {
      if (ev.declined) {
        continue;
      }
      const std::tm t = local(std::chrono::system_clock::to_time_t(ev.start));
      porDia[{t.tm_year + 1900, t.tm_mon, t.tm_mday}].push_back(&ev);
    }
    for (auto& [_, lista] : porDia) {
      std::ranges::sort(lista, [](const CalendarEvent* a, const CalendarEvent* b) { return a->start < b->start; });
    }
    m_eventosMostrados = m_svc.calendar->snapshot().events.size();
  }

  // .dia-g: "segunda-feira" grande e a data por extenso embaixo
  m_colAgenda->addChild(ui::label({.text = kDiaLongo[hoje.tm_wday], .fontSize = e::tDisplay * s,
                                   .fontWeight = FontWeight::SemiBold, .fontFamily = std::string(e::fonteSerifa), .color = e::tinta()}));
  m_colAgenda->addChild(ui::label({.text = std::format("{} de {} de {}", hoje.tm_mday, kMes[hoje.tm_mon],
                                                       hoje.tm_year + 1900),
                                   .fontSize = e::tLegenda * s, .color = e::tinta3()}));
  m_colAgenda->addChild(ui::row({.height = 10 * s}));

  // mês com ‹ ›
  auto cabMes = cabecalho("", e::tCorpo);
  if (auto* rotulo = dynamic_cast<Label*>(cabMes->children().front().get()); rotulo != nullptr) {
    rotulo->setText(std::format("{} de {}", kMes[mes0], ano));
  }
  for (int passo : {-1, 1}) {
    cabMes->addChild(ui::button({.glyph = passo < 0 ? "chevron-left" : "chevron-right", .glyphSize = e::iTexto * s,
                                 .customPalette = norvald::paletas::icone(), .radius = 7 * s, .width = 24 * s,
                                 .height = 24 * s, .onClick = [this, passo] {
                                   depois([this, passo] {
                                     m_mesDesvio += passo;
                                     m_diaSel = 0;
                                     m_agendaSuja = true;
                                     pedirRedesenho();
                                   });
                                 }}));
  }
  m_colAgenda->addChild(std::move(cabMes));

  // .cal: letras dos dias e a grade de 7 colunas (fora do mês em tinta3 apagada, hoje em musgo, ponto âmbar se há evento)
  auto letras = ui::row({.gap = 0.0F});
  for (const char* l : kLetra) {
    // cada letra num quadro da largura da célula (a largura do rótulo sozinho não segura: saía "DSTQQSS")
    letras->addChild(ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center, .width = kCelula * s,
                              .height = 20 * s},
                             ui::label({.text = l, .fontSize = e::tLegenda * s,
                                        .color = e::tinta3()})));
  }
  m_colAgenda->addChild(std::move(letras));

  const int inicio = diaDaSemana(ano, mes0, 1);
  const int dias = diasNoMes(ano, mes0);
  const int diasAntes = diasNoMes(mes0 == 0 ? ano - 1 : ano, (mes0 + 11) % 12);
  Flex* semana = nullptr;
  for (int i = 0; i < 42; ++i) {
    const int d = i - inicio + 1;
    if (i % 7 == 0) {
      if (d > dias) {
        break;
      }
      semana = static_cast<Flex*>(m_colAgenda->addChild(ui::row({.gap = 0.0F})));
    }
    const bool fora = d < 1 || d > dias;
    const int n = fora ? (d < 1 ? diasAntes + d : d - dias) : d;
    const bool eHoje = !fora && mesAtual && d == hoje.tm_mday;
    const bool escolhido = !fora && !eHoje && m_diaSel > 0 && d == m_diaSel;
    const bool temEvento = !fora && porDia.contains({ano, mes0, d});

    auto celula = ui::column(
        {.align = FlexAlign::Center, .justify = FlexJustify::Center, .gap = 0.0F,
         .fill = eHoje ? e::destaque()
                       : (escolhido ? e::cartaoHover() : e::transparente()),
         .radius = 8 * s, .width = kCelula * s, .height = 27 * s},
        ui::label({.text = std::to_string(n), .fontSize = e::tLegenda * s,
                   .fontWeight = FontWeight::Normal,
                   .color = eHoje ? e::sobreDestaque()
                                  : (fora ? e::porModo(e::rgb(0x93a091, 0.45F), e::rgb(0x353d34, 0.45F)) : e::tinta())})
    );
    if (temEvento) {
      celula->addChild(ui::box({.fill = e::ambar(), .radius = 2 * s, .width = 4 * s, .height = 4 * s}));
    }
    if (fora) {
      semana->addChild(std::move(celula));
    } else {
      semana->addChild(ui::inputArea({.width = kCelula * s,
                                      .height = 27 * s,
                                      .onClick = [this, data = std::format("{:04}-{:02}-{:02}", ano, mes0 + 1, d)](
                                                     const InputArea::PointerData&) {
                                        depois([data] { abrirAgenda(data); });
                                      }},
                                     std::move(celula)));
    }
  }
  m_colAgenda->addChild(ui::row({.height = 12 * s}));

  // .ev-l: barra âmbar de 3 px, hora em negrito e o título; a agenda embaixo em tinta3
  auto linhaEvento = [this, s](const CalendarEvent& ev) -> std::unique_ptr<Node> {
    const std::tm t = local(std::chrono::system_clock::to_time_t(ev.start));
    const std::string hora = ev.allDay ? "dia todo" : std::format("{:02}:{:02}", t.tm_hour, t.tm_min);
    auto conteudo = ui::column(
        {.align = FlexAlign::Stretch, .gap = 0.0F, .flexGrow = 1.0F},
        ui::separator({.color = e::linha(), .thickness = 1.0F, .spacing = 0.0F}),
        ui::row({.align = FlexAlign::Stretch, .gap = e::rGrupo * s, .paddingV = e::rGrupo * s},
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
                             .onClick = [this, data = dataDoCompromisso(ev)] { depois([data] { abrirAgenda(data); }); }});
    toque->addChild(std::move(conteudo));
    return toque;
  };

  auto cabDia = cabecalho(diaSel == hoje.tm_mday && mesAtual ? "Hoje" : "", e::tCorpo);
  if (!(diaSel == hoje.tm_mday && mesAtual)) {
    if (auto* rotulo = dynamic_cast<Label*>(cabDia->children().front().get()); rotulo != nullptr) {
      rotulo->setText(std::format("Dia {}", diaSel));
    }
  }
  cabDia->addChild(link("Abrir a Agenda", s, [] { depois([] { abrirAgenda({}); }); }));
  m_colAgenda->addChild(std::move(cabDia));
  // 22/12 (ele: "não tem rolagem nos compromissos, aí corta o texto"): a lista do dia rola no espaço que sobra
  ScrollView* rolagem = nullptr;
  m_colAgenda->addChild(ui::scrollView({.out = &rolagem, .scrollbarVisible = true, .flexGrow = 1.0F}));
  Flex* lista = rolagem->content();
  lista->setAlign(FlexAlign::Stretch);
  lista->setGap(0.0F);

  // até 5 compromissos no total (hoje + próximos dias); o clima saiu da coluna e virou chip em cima
  int restam = 5;
  if (auto it = porDia.find({ano, mes0, diaSel}); it != porDia.end()) {
    for (const auto* ev : it->second) {
      if (restam-- <= 0) {
        break;
      }
      lista->addChild(linhaEvento(*ev));
    }
  } else if (m_svc.calendar == nullptr || !m_svc.calendar->hasData()) {
    lista->addChild(norvald::esqueletoLista(3, s));
  } else {
    lista->addChild(ui::column(
        {.align = FlexAlign::Stretch},
        ui::separator({.color = e::linha(), .thickness = 1.0F, .spacing = 0.0F}),
        vazioComGlifo("calendar", "Nada marcado.", s)
    ));
  }

  // os próximos dois dias com compromisso (só na visão de hoje)
  if (mesAtual && m_diaSel == 0) {
    for (int k = 1; k <= 2; ++k) {
      std::tm prox = hoje;
      prox.tm_mday += k;
      prox.tm_hour = 12;
      std::mktime(&prox);
      auto it = porDia.find({prox.tm_year + 1900, prox.tm_mon, prox.tm_mday});
      if (it == porDia.end() || restam <= 0) {
        continue;
      }
      lista->addChild(ui::row({.height = 6 * s}));
      lista->addChild(ui::label({.text = std::format("{} {} de {}", kDiaCurto[prox.tm_wday], prox.tm_mday,
                                                           std::string(kMes[prox.tm_mon]).substr(0, 3) + "."),
                                       .fontSize = e::tLegenda * s,
                                       .color = e::tinta3()}));
      for (const auto* ev : it->second) {
        if (restam-- <= 0) {
          break;
        }
        lista->addChild(linhaEvento(*ev));
      }
    }
  }

  refazerClima();
  m_agendaSuja = false;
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
  m_iconesFaixa.clear(); // os Image* da fileira antiga morrem junto com ela
  if (m_rolaFaixa == nullptr) {
    return;
  }
  const float s = contentScale();
  Flex* lista = m_rolaFaixa->content();
  lista->clearChildren();
  lista->setAlign(FlexAlign::Stretch);
  lista->setGap(12 * s);
  lista->setPadding(16 * s, 20 * s);

  // 22/12 (v4, lado a lado com o protótipo, "#meio-topo"): título, e cada espaço é uma miniatura da tela com as
  // janelas desenhadas como blocos (o Wayfire não captura espaço fechado; ver espacos_miniatura.h), embaixo o
  // ponto na cor do espaço, o nome e quantas janelas. O aberto ganha aro de cobre. No fim, o "+" quadrado.
  lista->addChild(ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s},
                          ui::glyph({.glyph = "layout-grid", .glyphSize = e::iTexto * s, .color = e::tinta3()}),
                          ui::label({.text = "Espaços de trabalho", .fontSize = e::tCorpo * s, .color = e::tinta2()})));

  const auto areas = norvald::espacosEmUso(m_svc.platform);
  const auto miniaturas = m_svc.platform != nullptr
                              ? norvald::miniaturasPorEspaco(m_svc.platform->workspaceWindowAssignments(nullptr), 3)
                              : std::unordered_map<std::string, norvald::MiniaturaDoEspaco>{};
  const float altMini = 66 * s;
  auto fila = ui::row({.align = FlexAlign::Start, .gap = e::rBloco * s});
  for (std::size_t i = 0; i < areas.size() && i < 16; ++i) {
    const Workspace& w = areas[i];
    norvald::MiniaturaDoEspaco mini;
    if (const auto it = miniaturas.find(w.name); it != miniaturas.end()) mini = it->second;
    const std::string id = w.id;
    const std::uint32_t cor = norvald::AroEspaco::instancia().corDe(norvald::nomeDoEspaco(w));

    auto paleta = norvald::paletas::cartao();
    paleta.normal.bg = e::cartao();
    paleta.normal.border = w.active ? norvald::estilo::cobre(0.85F) : e::fio(0.10F, 0.13F);
    paleta.hover.bg = e::cartaoHover();
    paleta.hover.border = norvald::estilo::cobre(w.active ? 0.95F : 0.45F);
    paleta.pressed = paleta.hover;
    auto tela = ui::button({.customPalette = paleta, .paddingV = e::rGrupo * s, .paddingH = e::rGrupo * s, .gap = e::rGrupo * s,
                            .radius = 10 * s, .height = altMini, .flexGrow = 1.0F, .onClick = [this, id] {
                              if (m_svc.platform != nullptr) m_svc.platform->activateWorkspace(id);
                              depois([] { PanelManager::instance().closePanelById("meio"); });
                            }});
    // as janelas: até 3 blocos lado a lado, cada um com o ícone do app no meio; espaço vazio fica vazio
    const std::size_t blocos = std::min<std::size_t>(3, std::max<std::size_t>(mini.apps.size(),
                                                                              mini.janelas > 0 ? 1 : 0));
    for (std::size_t k = 0; k < blocos; ++k) {
      auto bloco = ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center,
                            .fill = e::fio(0.07F, 0.08F), .radius = 5 * s,
                            .border = e::fio(0.12F, 0.14F), .height = altMini - 16 * s,
                            .flexGrow = 1.0F});
      if (k < mini.apps.size()) {
        const auto& app = mini.apps[k];
        auto img = std::make_unique<Image>();
        Image* ptr = img.get();
        img->setFrameSize(kIconeMini * s, kIconeMini * s);
        img->setFit(ImageFit::Contain);
        bloco->addChild(std::move(img));
        std::string caminho = m_icones.resolve(app.icone.empty() ? app.appId : app.icone,
                                               static_cast<int>(kIconeMini * s));
        if (caminho.empty()) caminho = m_icones.resolve("application-x-executable", static_cast<int>(kIconeMini * s));
        m_iconesFaixa.push_back({ptr, caminho, false});
      }
      tela->addChild(std::move(bloco));
    }
    auto rotulo = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingH = 2 * s});
    rotulo->addChild(ui::box({.fill = fixedColorSpec(e::rgb(cor)), .radius = 4 * s, .width = 7 * s, .height = 7 * s}));
    rotulo->addChild(ui::label({.text = norvald::nomeDoEspaco(w), .fontSize = e::tCorpo * s, .color = e::tinta(),
                                .maxLines = 1, .flexGrow = 1.0F}));
    rotulo->addChild(ui::label({.text = mini.janelas == 0 ? std::string("vazio") : norvald::textoJanelas(mini.janelas),
                                .fontSize = e::tLegenda * s, .color = e::tinta3(), .maxLines = 1}));
    fila->addChild(ui::column({.align = FlexAlign::Stretch, .gap = e::rGrupo * s, .maxWidth = 236 * s, .flexGrow = 1.0F,
                               .configure = [](Flex& f) {
                                 f.setMinWidth(0.0F);
                               }},
                              std::move(tela), std::move(rotulo)));
  }
  // .mt-novo: quadrado tracejado (aqui contínuo e apagado) com o "+"
  auto paletaMais = norvald::paletas::cartao();
  paletaMais.normal.bg = e::transparente();
  paletaMais.normal.border = e::fio(0.16F, 0.22F);
  paletaMais.hover.bg = e::fio(0.06F, 0.07F);
  paletaMais.hover.border = norvald::estilo::cobre(0.5F);
  fila->addChild(ui::button({.glyph = "plus", .glyphSize = e::iBotao * s, .customPalette = paletaMais,
                             .tooltip = "Novo espaço", .radius = 10 * s, .width = altMini * 0.85F, .height = altMini,
                             .onClick = [] {
                               depois([] {
                                 auto& pm = PanelManager::instance();
                                 pm.closePanelById("meio");
                                 pm.openPanel("espacos", PanelOpenRequest{.context = "novo"});
                               });
                             }}));
  lista->addChild(std::move(fila));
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
  auto raiz = ui::row({.out = &m_raiz, .align = FlexAlign::Stretch, .gap = 0.0F, .flexGrow = 1.0F});

  // Avisos: "Limpar" esvazia o histórico (o Não perturbe fica só no painel rápido, R3)
  auto colAvisos = coluna(0.0F);
  auto cabAvisos = cabecalho("Avisos", e::tSubtitulo);
  cabAvisos->addChild(link("Limpar", s, [this] {
    depois([this] {
      m_svc.notifications->clearHistory();
      m_avisosSujos = true;
      pedirRedesenho();
    });
  }));
  colAvisos->addChild(std::move(cabAvisos));
  colAvisos->addChild(ui::row({.height = 10 * s}));
  colAvisos->addChild(ui::scrollView({.out = &m_rolaAvisos, .scrollbarVisible = true, .flexGrow = 1.0F}));
  raiz->addChild(std::move(colAvisos));
  raiz->addChild(ui::separator({.color = e::linha(), .thickness = 1.0F, .spacing = 0.0F,
                                .orientation = SeparatorOrientation::VerticalRule}));

  // Tarefas: filtro por lista, "Abrir Tarefas" no Google, lista e a entrada .entrada
  auto colTarefas = coluna(0.0F);
  auto cabTarefas = cabecalho("Tarefas", e::tSubtitulo);
  cabTarefas->addChild(link("Todas", s, [this] {
    depois([this] {
      proximoFiltro();
      m_tarefasSujas = true;
      pedirRedesenho();
    });
  }));
  cabTarefas->addChild(link("Abrir Tarefas", s, [] {
    depois([] {
      PanelManager::instance().closePanelById("meio");
      if (norvald::abrirTarefas()) norvald::abrirTarefas()();
    });
  }));
  m_cabTarefas = static_cast<Flex*>(colTarefas->addChild(std::move(cabTarefas)));
  colTarefas->addChild(ui::row({.height = 4 * s}));
  colTarefas->addChild(ui::scrollView({.out = &m_rolaTarefas, .scrollbarVisible = true, .flexGrow = 1.0F}));
  colTarefas->addChild(ui::row({.height = 10 * s}));
  colTarefas->addChild(ui::input({.out = &m_nova,
                                  .placeholder = "Nova tarefa… (↵)",
                                  .fontSize = e::tCorpo * s,
                                  .controlHeight = 36 * s,
                                  .onSubmit = [this](const std::string& texto) {
                                    std::string titulo = texto;
                                    std::erase_if(titulo, [](char c) { return c == '\n' || c == '\r'; });
                                    if (titulo.empty() || m_tarefas == nullptr) {
                                      return;
                                    }
                                    const std::string lista = listaParaNova();
                                    depois([this, lista, titulo] {
                                      if (m_nova != nullptr) {
                                        m_nova->setValue("");
                                      }
                                      m_tarefas->criar(lista, titulo);
                                    });
                                  }}));
  raiz->addChild(std::move(colTarefas));
  raiz->addChild(ui::separator({.color = e::linha(), .thickness = 1.0F, .spacing = 0.0F,
                                .orientation = SeparatorOrientation::VerticalRule}));

  // Agenda: coluna de 300 px refeita inteira quando muda
  auto colAgenda = coluna(kLarguraAgenda);
  m_colAgenda = colAgenda.get();
  raiz->addChild(std::move(colAgenda));

  m_tarefasSujas = m_avisosSujos = m_agendaSuja = m_faixaSuja = true;
  // 14/12, ele: espaços e clima "separados do restante". O painel não tem fundo (hasDecoration false):
  // cada bloco é um vidro próprio, com um vão entre eles por onde aparece o papel de parede.
  const auto vidro = [s](Flex& f) {
    f.setFill(e::vidro()); // vidro único: o Wayfire desfoca por trás (22/12)
    f.setBorder(e::aro(), 1.0F);
    f.setRadius(e::raioPainel * s);
  };
  auto externo = ui::column({.out = &m_externo, .align = FlexAlign::Stretch, .gap = e::rGrupo * s});
  // 22/12: abas Dia | Sistema, num vidro próprio, alinhadas ao centro como a ilha
  auto caixaAbas = ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center});
  auto abas = ui::row({.out = &m_abas, .align = FlexAlign::Center, .gap = e::rColado * s, .padding = e::rColado * s});
  vidro(*abas);
  abas->setRadius((e::raioControle + e::rColado) * s);
  caixaAbas->addChild(std::move(abas));
  externo->addChild(std::move(caixaAbas));
  auto topo = ui::row({.align = FlexAlign::Stretch, .gap = e::rGrupo * s, .height = kAlturaTopo * s});
  m_topoDia = topo.get();
  // 14/12: o vidro fica num invólucro; o que é refeito (tirando todos os filhos) fica sem fundo.
  // Com o fundo no próprio Flex, a limpeza apagava o nó do fundo e o layout seguinte derrubava a casca.
  // 21/12 (v4, ele): no clique a música sai (fica só na ilha espiada) e os Espaços vão de ponta a ponta; o clima fica no chip.
  auto caixaFaixa = ui::row({.align = FlexAlign::Stretch, .flexGrow = 1.0F});
  vidro(*caixaFaixa);
  caixaFaixa->addChild(ui::scrollView({.out = &m_rolaFaixa, .scrollbarVisible = false, .flexGrow = 1.0F}));
  topo->addChild(std::move(caixaFaixa));
  // 22/12 (v4): o chip do clima saiu daqui; o clima fica na própria ilha (#meio .clima{display:none} no protótipo)
  externo->addChild(std::move(topo));
  vidro(*raiz);
  externo->addChild(std::move(raiz));
  // ficha do clima: nasce escondida, no lugar das colunas quando aberta
  auto caixaFicha = ui::row({.align = FlexAlign::Stretch, .flexGrow = 1.0F, .visible = false,
                             .participatesInLayout = false});
  vidro(*caixaFicha);
  caixaFicha->addChild(ui::column({.out = &m_ficha, .align = FlexAlign::Stretch, .flexGrow = 1.0F}));
  externo->addChild(std::move(caixaFicha));
  // página Sistema: o rápido inteiro, na largura dele, centrado; o respiro de 20 que o host dava vem daqui
  auto caixaSistema = ui::row({.align = FlexAlign::Start, .justify = FlexJustify::Center, .flexGrow = 1.0F,
                               .visible = false, .participatesInLayout = false});
  m_caixaSistema = caixaSistema.get();
  auto vidroSistema = ui::column({.align = FlexAlign::Stretch, .padding = e::e5 * s,
                                  .width = (e::larguraRapido + 2 * e::e5) * s});
  vidro(*vidroSistema);
  m_rapido->setContentScale(s);
  m_rapido->create();
  // rola por dentro quando não cabe (lista do Wi-Fi aberta na tela do Mac)
  vidroSistema->addChild(ui::scrollView({.out = &m_rolaSistema, .scrollbarVisible = true,
                                         .viewportPaddingH = 0.0F, .viewportPaddingV = 0.0F}));
  m_rolaSistema->content()->setAlign(FlexAlign::Stretch);
  if (auto r = m_rapido->releaseRoot()) m_rolaSistema->content()->addChild(std::move(r));
  caixaSistema->addChild(std::move(vidroSistema));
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
  m_aberta.clear();
  m_filtro.clear();
  m_mesDesvio = 0;
  m_diaSel = 0;
  m_tarefasSujas = m_avisosSujos = m_agendaSuja = true;
  if (m_tarefas != nullptr) {
    m_tarefas->atualizar();
  }
  if (m_svc.notifications != nullptr) {
    m_svc.notifications->markNotificationHistorySeen();
  }
}

void NorvaldMeioPanel::onClose() {
  m_rapido->onClose();
  m_abas = nullptr;
  m_rolaSistema = nullptr;
  m_topoDia = m_caixaSistema = nullptr;
  m_iconesFaixa.clear();
  m_rolaFaixa = nullptr;
  m_ficha = nullptr;
  m_raiz = m_colAgenda = m_cabTarefas = nullptr;
  m_externo = m_clima = nullptr;
  m_rolaAvisos = m_rolaTarefas = nullptr;
  m_nova = nullptr;
  m_revisaoTarefas = UINT64_MAX;
  m_avisosMostrados = m_eventosMostrados = SIZE_MAX;
  clearReleasedRoot();
  norvald::IlhaControle::instancia().meioFechado();
}

void NorvaldMeioPanel::doLayout(Renderer& renderer, float width, float height) {
  if (m_externo == nullptr) {
    return;
  }
  if (m_pagina == Pagina::Sistema && m_rolaSistema != nullptr) {
    // a página tem a altura do próprio conteúdo, até o que sobra embaixo das abas
    const float s = contentScale();
    m_rapido->prepararBandeja(renderer);
    const float natural = m_rapido->measureContentHeight(renderer, e::larguraRapido * s);
    const float livre = height - (kAlturaAbas + e::rGrupo + 2 * e::e5) * s;
    m_rolaSistema->setSize(e::larguraRapido * s, std::max(1.0F, std::min(natural, livre)));
  }
  m_externo->setSize(width, height);
  m_externo->layout(renderer);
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
  // ícones dos apps nos cartões dos espaços: carregam aqui, onde há o Renderer (igual à grade de apps)
  for (auto& icone : m_iconesFaixa) {
    if (!icone.pronto && icone.imagem != nullptr && !icone.caminho.empty()) {
      icone.pronto = icone.imagem->setSourceFile(
          renderer, icone.caminho, {.targetSize = static_cast<int>(kIconeMini * contentScale()), .mipmap = true}
      );
    }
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
