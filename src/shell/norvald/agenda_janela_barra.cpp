// Norvald OS: barra de cima e lateral da janela da Agenda (título, Hoje ‹ ›, busca, Dia/Semana/Mês/Programação,
// Criar, mini calendário, agendas e o aviso de estado).

#include "config/config_service.h"
#include "core/deferred_call.h"
#include "shell/norvald/agenda_janela.h"
#include "shell/norvald/agenda_pecas.h"
#include "shell/norvald/janela_padrao.h"
#include "shell/panel/panel_manager.h"
#include "ui/controls/flex.h"
#include "ui/controls/input.h"
#include "ui/controls/label.h"

#include <nlohmann/json.hpp>

#include <format>

namespace e = norvald::estilo;
namespace ag = norvald::agenda;
namespace pc = norvald::agenda::pecas;
using std::chrono::days;

std::string NorvaldAgendaJanela::tituloDoPeriodo() const {
  const auto c = ag::civil(m_ref);
  const auto mes = ag::nomeDoMes(static_cast<unsigned>(c.month()));
  const int ano = static_cast<int>(c.year());
  // meia tela: "dezembro de 2026" saía cortado ao lado da busca
  if (m_ladoNo != nullptr && !m_ladoNo->visible()) {
    const auto dia = static_cast<unsigned>(c.day());
    return m_vista == Vista::Dia ? std::format("{} {}.", dia, mes.substr(0, 3)) : std::format("{}. {}", mes.substr(0, 3), ano);
  }
  switch (m_vista) {
  case Vista::Semana:
    return ag::tituloDaSemana(ag::inicioDaSemana(m_ref), ag::inicioDaSemana(m_ref) + days(6));
  case Vista::Mes:
    return std::format("{} de {}", mes, ano);
  default:
    return std::format("{} de {} de {}", static_cast<unsigned>(c.day()), mes, ano);
  }
}

void NorvaldAgendaJanela::refazerBarra() {
  m_sujoBarra = false;
  if (m_barra == nullptr || m_ferramentas == nullptr) return;
  const float s = escala();
  const std::size_t marcada = m_vista == Vista::Dia ? 0 : m_vista == Vista::Semana ? 1 : m_vista == Vista::Mes ? 2 : 3;
  // a busca não se refaz enquanto é usada: só o título e o modo marcado mudam
  if (!m_barra->children().empty()) {
    if (m_titulo != nullptr) m_titulo->setText(tituloDoPeriodo());
    if (m_modos != nullptr) {
      std::size_t i = 0;
      for (auto& b : m_modos->children()) {
        if (auto* botao = dynamic_cast<Button*>(b.get()); botao != nullptr) {
          botao->setSelected(i++ == marcada);
        }
      }
    }
    return;
  }

  m_barra->addChild(ui::label({.text = "Agenda", .fontSize = e::tTitulo * s,
                               .fontFamily = std::string(e::fonteSerifa), .color = e::tinta(), .flexGrow = 1.0F}));
  m_barra->addChild(norvald::janela::botoes({
      .appId = "norvald-agenda",
      .minimizar = [this] { if (m_surface) m_surface->minimize(); },
      .maximizar = [this] { if (m_surface) m_surface->toggleMaximized(); },
      .fechar = [this] { depois([this] { fechar(); }); },
  }, s));

  auto* f = m_ferramentas;
  f->addChild(pc::botao("Hoje", s, [this] {
    depois([this] {
      m_rolarParaCedo = true;
      irParaDia(hoje(), false);
    });
  }));
  f->addChild(pc::icone("chevron-left", s, [this] { depois([this] { andar(-1); }); }, "Anterior"));
  f->addChild(pc::icone("chevron-right", s, [this] { depois([this] { andar(1); }); }, "Próximo"));
  f->addChild(ui::row({.width = e::rGrupo * s, .height = 1}));
  f->addChild(ui::label({.out = &m_titulo, .text = tituloDoPeriodo(), .fontSize = e::tTitulo * s,
                         .fontFamily = std::string(e::fonteSerifa), .color = e::tinta(), .maxLines = 1,
                         .flexGrow = 1.0F}));
  auto busca = norvald::janela::busca({.out = &m_campoBusca, .placeholder = "Buscar",
                         .onChange = [this](const std::string& t) {
                           m_busca = t;
                           // buscar mostra a Programação com o que casa
                           if (!t.empty()) m_vista = Vista::Programacao;
                           sujar(true, false, true, false);
                         }}, s);
  busca->setMinWidth(160 * s);
  busca->setMaxWidth(160 * s);
  f->addChild(std::move(busca));
  auto modos = ui::row({.out = &m_modos, .align = FlexAlign::Center, .gap = 2 * s, .padding = 2 * s,
                        .fill = e::cartao(), .radius = 10 * s});
  auto paleta = norvald::paletas::navegacao();
  paleta.selected = Button::ButtonStateColors{.bg = e::destaque(), .border = e::transparente(),
                                              .label = e::sobreDestaque()};
  const std::pair<const char*, Vista> vistas[] = {
      {"Dia", Vista::Dia}, {"Semana", Vista::Semana}, {"Mês", Vista::Mes}, {"Programação", Vista::Programacao}
  };
  std::size_t i = 0;
  for (const auto& [nome, v] : vistas) {
    modos->addChild(ui::button({.text = nome, .fontSize = e::tLegenda * s, .selected = i++ == marcada,
                                .customPalette = paleta, .paddingH = e::rGrupo * s, .radius = 8 * s,
                                .height = 24 * s, .onClick = [this, v] { depois([this, v] { trocarVista(v); }); }}));
  }
  f->addChild(std::move(modos));
}

void NorvaldAgendaJanela::refazerAviso() {
  if (m_aviso == nullptr) return;
  const float s = escala();
  const auto& fonte = m_servico->fonte();
  std::string texto;
  bool erro = false;
  if (!fonte.erro().empty()) {
    texto = "Não salvou. " + fonte.erro() + ".";
    erro = true;
  } else {
    switch (fonte.estado()) {
    case ag::Fonte::Estado::Carregando:
      texto = "Carregando a agenda…";
      break;
    case ag::Fonte::Estado::SemConta:
      texto = "Sem conta de agenda. Entre com o Google em Contas on-line.";
      break;
    case ag::Fonte::Estado::SemInternet:
      texto = "Sem internet: aparece o que já foi lido.";
      break;
    case ag::Fonte::Estado::Pronto:
      if (m_vista != Vista::Programacao && m_servico->entre(primeiroDiaVisivel(), ultimoDiaVisivel()).empty()) {
        texto = "Nada marcado neste período.";
      }
      break;
    }
  }
  // o mesmo aviso de antes fica como está (senão cada quadro refaria a linha)
  auto* rotulo = m_aviso->children().empty() ? nullptr : dynamic_cast<Label*>(m_aviso->children().front().get());
  if (rotulo != nullptr && rotulo->text() == texto) return;
  if (rotulo == nullptr && texto.empty()) return;
  m_aviso->clearChildren();
  m_aviso->setMinHeight(texto.empty() ? 0.0F : 30 * s);
  m_sujoVista = true; // a área da vista muda de altura
  if (texto.empty()) return;
  m_aviso->addChild(ui::label({.text = texto, .fontSize = e::tLegenda * s, .color = erro ? e::erro() : e::tinta2(),
                               .maxLines = 2, .flexGrow = 1.0F}));
  if (erro) {
    m_aviso->addChild(pc::icone("x", s, [this] {
      depois([this] {
        m_servico->fonte().esquecerErro();
        sujar(false, false, true, false);
      });
    }));
  } else if (fonte.estado() == ag::Fonte::Estado::SemConta) {
    m_aviso->addChild(pc::botao("Contas on-line", s, [] {
      DeferredCall::callLater(
          [] { PanelManager::instance().openPanel("central", PanelOpenRequest{.context = "contas"}); }
      );
    }));
  }
}

void NorvaldAgendaJanela::refazerLateral() {
  m_sujoLateral = false;
  if (m_lateral == nullptr) return;
  const float s = escala();
  m_lateral->clearChildren();

  auto criar = ui::row({.align = FlexAlign::Center, .paddingV = e::rColado * s});
  criar->addChild(ui::button({.text = "Criar", .glyph = "plus", .fontSize = e::tSubtitulo * s,
                              .glyphSize = e::iLista * s, .customPalette = norvald::paletas::botao(true),
                              .paddingH = e::rBloco * s, .gap = e::rGrupo * s, .radius = 16 * s, .height = 40 * s,
                              .onClick = [this] {
                                depois([this] {
                                  abrirCriar(m_ref, std::nullopt, Ancora{.x = 220 * escala(), .y = 60 * escala()});
                                });
                              }}));
  m_lateral->addChild(std::move(criar));
  m_lateral->addChild(ui::row({.height = e::rGrupo * s}));

  // mini calendário
  const auto c = ag::civil(m_mini);
  auto cab = ui::row({.align = FlexAlign::Center, .gap = 0.0F, .paddingH = e::rColado * s});
  cab->addChild(ui::label({.text = std::format("{} de {}", ag::nomeDoMes(static_cast<unsigned>(c.month())),
                                               static_cast<int>(c.year())),
                           .fontSize = e::tLegenda * s, .fontWeight = FontWeight::SemiBold, .color = e::tinta(),
                           .flexGrow = 1.0F}));
  for (const int passo : {-1, 1}) {
    cab->addChild(pc::icone(passo < 0 ? "chevron-left" : "chevron-right", s, [this, passo] {
      depois([this, passo] {
        m_mini = ag::somarMeses(m_mini, passo);
        sujar(false, true, false, false);
      });
    }));
  }
  m_lateral->addChild(std::move(cab));
  const float lado = 28 * s;
  auto letras = ui::row({.gap = 0.0F});
  for (const char* l : {"D", "S", "T", "Q", "Q", "S", "S"}) {
    letras->addChild(ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center, .width = lado,
                              .height = 20 * s},
                             ui::label({.text = l, .fontSize = e::tLegenda * s, .color = e::tinta3()})));
  }
  m_lateral->addChild(std::move(letras));
  const Dia ini = ag::inicioDaGradeDoMes(m_mini);
  const Dia agora = hoje();
  Flex* semana = nullptr;
  for (int i = 0; i < 42; ++i) {
    if (i % 7 == 0) {
      semana = static_cast<Flex*>(m_lateral->addChild(ui::row({.gap = 0.0F})));
    }
    const Dia d = ini + days(i);
    const bool fora = ag::civil(d).month() != c.month();
    auto paleta = norvald::paletas::navegacao();
    paleta.normal.label = fora ? e::tinta3() : e::tinta();
    if (d == agora) {
      paleta.normal = Button::ButtonStateColors{.bg = e::destaque(), .border = e::transparente(),
                                                .label = e::sobreDestaque()};
      paleta.hover = paleta.pressed = paleta.normal;
    }
    paleta.selected = d == agora ? paleta.normal
                                 : Button::ButtonStateColors{.bg = e::cartaoHover(), .border = e::transparente(),
                                                             .label = e::tinta()};
    semana->addChild(ui::button({.text = std::to_string(static_cast<unsigned>(ag::civil(d).day())),
                                 .fontSize = e::tLegenda * s, .selected = d == m_ref, .customPalette = paleta,
                                 .padding = 0.0F, .radius = 13 * s, .width = lado, .height = 26 * s,
                                 .onClick = [this, d] { depois([this, d] { irParaDia(d, false); }); }}));
  }

  const auto agendas = m_servico->fonte().agendas();
  const auto grupo = [&](const char* titulo, bool minhas) {
    bool primeiro = true;
    for (const auto& a : agendas) {
      if (a.editavel != minhas) continue;
      if (primeiro) {
        m_lateral->addChild(ui::row({.height = e::rBloco * s}));
        m_lateral->addChild(ui::row({.paddingH = e::rGrupo * s},
                                    ui::label({.text = titulo, .fontSize = e::tLegenda * s, .color = e::tinta3()})));
        m_lateral->addChild(ui::row({.height = e::rColado * s}));
        primeiro = false;
      }
      const bool on = !m_servico->escondida(a.id);
      const Color cor = pc::corDe(a.cor);
      auto marca = ui::box({.width = 14 * s, .height = 14 * s, .configure = [cor, on, s](Box& b) {
                              b.setStyle(RoundedRectStyle{.fill = on ? cor : rgba(0, 0, 0, 0), .border = cor,
                                                          .radius = Radii(3 * s), .borderWidth = 2 * s});
                            }});
      auto item = ui::button({.contentAlign = ButtonContentAlign::Start,
                              .customPalette = norvald::paletas::navegacao(), .paddingV = e::rColado * s,
                              .paddingH = e::rGrupo * s, .gap = e::rGrupo * s, .radius = 8 * s, .height = 28 * s,
                              .onClick = [this, id = a.id, on] {
                                depois([this, id, on] {
                                  m_servico->esconder(id, on);
                                  if (m_config != nullptr && !m_demo) {
                                    const nlohmann::json ids = m_servico->escondidas();
                                    m_config->setStateString("norvald_agenda", "escondidas", ids.dump());
                                  }
                                });
                              }});
      item->addChild(std::move(marca));
      item->addChild(ui::label({.text = a.nome, .fontSize = e::tCorpo * s, .color = on ? e::tinta() : e::tinta3(),
                                .maxLines = 1, .flexGrow = 1.0F}));
      m_lateral->addChild(std::move(item));
    }
  };
  grupo("Minhas agendas", true);
  grupo("Outras agendas", false);
}
