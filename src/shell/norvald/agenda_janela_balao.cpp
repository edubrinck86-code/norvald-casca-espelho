// Norvald OS: o que fica por cima da Agenda: balão do evento, criação rápida, a pergunta "só este ou todos" e o
// aviso de desfazer.

#include "net/url_open.h"
#include "shell/norvald/agenda_frase.h"
#include "shell/norvald/agenda_google_json.h"
#include "shell/norvald/agenda_janela.h"
#include "shell/norvald/agenda_pecas.h"
#include "ui/controls/flex.h"
#include "ui/controls/glyph.h"
#include "ui/controls/input.h"
#include "ui/controls/label.h"

#include <algorithm>
#include <format>

namespace e = norvald::estilo;
namespace ag = norvald::agenda;
namespace pc = norvald::agenda::pecas;
using std::chrono::days;

namespace {
  constexpr float kLarguraBalao = 390.0F;

  std::unique_ptr<Flex> cartao(float s, float largura) {
    return ui::column({.align = FlexAlign::Stretch, .gap = e::rGrupo * s, .padding = e::rBloco * s,
                       .width = largura * s,
                       .configure = [s](Flex& f) {
                         f.setFill(e::vidro(0.98F));
                         f.setBorder(e::linhaForte(), 1.0F);
                         f.setRadius(14 * s);
                       }});
  }

  // .ag-pop .ln: ícone de 22 e o texto
  std::unique_ptr<Flex> comIcone(float s, const char* glifo, std::unique_ptr<Node> conteudo) {
    return ui::row({.align = FlexAlign::Start, .gap = e::rGrupo * s},
                   ui::glyph({.glyph = glifo, .glyphSize = e::iBotao * s, .color = e::tinta2(), .width = 22 * s}),
                   std::move(conteudo));
  }

  std::unique_ptr<Label> frase(float s, std::string t, ColorSpec cor, float corpo, int linhas = 3) {
    return ui::label({.text = std::move(t), .fontSize = corpo * s, .color = cor,
                      .maxWidth = (kLarguraBalao - 70) * s, .maxLines = linhas, .flexGrow = 1.0F});
  }

  std::string respostaEmPt(const std::string& r) {
    if (r == "accepted") return "vai";
    if (r == "declined") return "não vai";
    if (r == "tentative") return "talvez";
    return "aguardando";
  }
} // namespace

void NorvaldAgendaJanela::abrirBalao(const Evento& ev, Ancora a) {
  m_evento = ev;
  m_ancora = a;
  m_sobre = Sobre::Balao;
  m_entrada.setFocus(nullptr);
  sujar(false, false, false, true);
}

void NorvaldAgendaJanela::abrirCriar(Dia dia, std::optional<ag::Trecho> trecho, Ancora a) {
  m_criarDia = dia;
  m_criarTrecho = trecho;
  m_frase.clear();
  m_ancora = a;
  m_form = Formulario{};
  for (const auto& agenda : m_servico->fonte().agendas()) {
    if (agenda.editavel && !m_servico->escondida(agenda.id)) {
      m_form.agendaId = agenda.id;
      break;
    }
  }
  m_sobre = Sobre::Criar;
  sujar(false, false, false, true);
}

void NorvaldAgendaJanela::fecharSobre() {
  if (m_sobre == Sobre::Nada) return;
  m_sobre = Sobre::Nada;
  m_entrada.setFocus(nullptr);
  // refaz a vista: sai o bloco marcado pelo arrasto
  sujar(false, false, true, true);
}

void NorvaldAgendaJanela::perguntar(const std::string& titulo, const Evento& antes,
                                    const std::optional<Rascunho>& depoisDe) {
  m_perguntaTitulo = titulo;
  m_evento = antes;
  m_perguntaDepois = depoisDe;
  m_sobre = Sobre::Pergunta;
  m_entrada.setFocus(nullptr);
  sujar(false, false, true, true);
}

void NorvaldAgendaJanela::apagar(const Evento& ev) {
  if (!ev.editavel) return;
  if (!ev.serieId.empty()) {
    perguntar("Excluir evento que se repete", ev, std::nullopt);
    return;
  }
  fecharSobre();
  m_servico->apagar(ev, Alcance::SoEste);
}

void NorvaldAgendaJanela::aplicar(const Evento& antes, const Rascunho& depoisDe) {
  if (ag::corpoDeAlterar(ag::rascunhoDe(antes), depoisDe, m_servico->fuso()).empty()
      && antes.agendaId == depoisDe.agendaId) {
    fecharSobre();
    return;
  }
  if (!antes.serieId.empty()) {
    perguntar("Editar evento que se repete", antes, depoisDe);
    return;
  }
  fecharSobre();
  m_servico->fonte().alterar(antes, depoisDe, Alcance::SoEste);
}

std::unique_ptr<Flex> NorvaldAgendaJanela::montarPergunta(float s) {
  auto c = cartao(s, 340);
  c->addChild(ui::label({.text = m_perguntaTitulo, .fontSize = e::tSubtitulo * s, .fontWeight = FontWeight::SemiBold,
                         .color = e::tinta()}));
  const bool todosVale = !m_perguntaDepois
      || ag::serieAceita(ag::rascunhoDe(m_evento), *m_perguntaDepois, m_servico->fuso());
  const auto responder = [this](Alcance alcance) {
    depois([this, alcance] {
      const Evento ev = m_evento;
      const auto novo = m_perguntaDepois;
      fecharSobre();
      if (novo) {
        m_servico->fonte().alterar(ev, *novo, alcance);
      } else {
        m_servico->apagar(ev, alcance);
      }
    });
  };
  c->addChild(pc::botao("Só este evento", s, [responder] { responder(Alcance::SoEste); }, true));
  auto todos = pc::botao("Todos os eventos", s, [responder] { responder(Alcance::Todos); });
  todos->setEnabled(todosVale);
  c->addChild(std::move(todos));
  // partir a série em duas não sai limpo nesta versão
  auto seguintes = pc::botao("Este e os seguintes (ainda não)", s, [] {});
  seguintes->setEnabled(false);
  c->addChild(std::move(seguintes));
  if (!todosVale) {
    c->addChild(ui::label({.text = "Mudar o dia vale só para este evento.", .fontSize = e::tLegenda * s,
                           .color = e::tinta3(), .maxLines = 2}));
  }
  c->addChild(pc::botao("Cancelar", s, [this] { depois([this] { fecharSobre(); }); }));
  return c;
}

std::unique_ptr<Flex> NorvaldAgendaJanela::montarBalao(float s) {
  const Evento& ev = m_evento;
  auto c = cartao(s, kLarguraBalao);
  auto topo = ui::row({.align = FlexAlign::Center, .justify = FlexJustify::End, .gap = 2 * s});
  if (ev.editavel) {
    topo->addChild(pc::icone("pencil", s, [this] {
      depois([this] { abrirEditor(m_evento, ag::rascunhoDe(m_evento)); });
    }, "Editar (E)"));
    topo->addChild(pc::icone("trash", s, [this] { depois([this] { apagar(m_evento); }); }, "Excluir (Delete)"));
  }
  topo->addChild(pc::icone("x", s, [this] { depois([this] { fecharSobre(); }); }, "Fechar (Esc)"));
  c->addChild(std::move(topo));

  const Color cor = pc::corDe(ev.cor);
  auto cab = ui::column({.align = FlexAlign::Start, .gap = e::rColado * s, .flexGrow = 1.0F});
  cab->addChild(frase(s, ev.titulo.empty() ? "(Sem título)" : ev.titulo, e::tinta(), e::tTitulo));
  cab->addChild(frase(s, ag::quandoDoEvento(ev, m_servico->fuso()), e::tinta2(), e::tCorpo));
  if (!ev.serieId.empty()) {
    cab->addChild(frase(s, "Evento que se repete", e::tinta2(), e::tCorpo));
  }
  c->addChild(ui::row({.align = FlexAlign::Start, .gap = e::rGrupo * s},
                      ui::row({.justify = FlexJustify::Center, .paddingV = e::rColado * s, .width = 22 * s},
                              ui::box({.width = 14 * s, .height = 14 * s, .configure = [cor, s](Box& b) {
                                         b.setStyle(RoundedRectStyle{.fill = cor, .radius = Radii(4 * s)});
                                       }})),
                      std::move(cab)));

  if (ev.reuniao.starts_with("http")) {
    auto col = ui::column({.align = FlexAlign::Start, .gap = e::rColado * s, .flexGrow = 1.0F});
    col->addChild(pc::botao("Entrar na reunião", s, [url = ev.reuniao] { (void)net::openInBrowser(url); }, true));
    col->addChild(frase(s, ev.reuniao, e::tinta3(), e::tLegenda, 1));
    c->addChild(comIcone(s, "video", std::move(col)));
  }
  if (!ev.local.empty() && !ev.local.starts_with("http")) {
    c->addChild(comIcone(s, "map-pin", frase(s, ev.local, e::tinta(), e::tCorpo)));
  }
  if (!ev.convidados.empty()) {
    const auto sim = std::ranges::count(ev.convidados, std::string("accepted"), &ag::Convidado::resposta);
    auto col = ui::column({.align = FlexAlign::Stretch, .gap = e::rColado * s, .flexGrow = 1.0F});
    col->addChild(frase(s, std::format("{} convidados · {} sim", ev.convidados.size(), sim), e::tinta(), e::tCorpo));
    // só leitura; muitos viram "e mais N"
    for (std::size_t i = 0; i < std::min<std::size_t>(ev.convidados.size(), 6); ++i) {
      col->addChild(ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s},
                            ui::label({.text = ev.convidados[i].nome, .fontSize = e::tLegenda * s,
                                       .color = e::tinta2(), .maxLines = 1, .flexGrow = 1.0F}),
                            ui::label({.text = respostaEmPt(ev.convidados[i].resposta),
                                       .fontSize = e::tLegenda * s, .color = e::tinta3()})));
    }
    if (ev.convidados.size() > 6) {
      col->addChild(frase(s, std::format("e mais {}", ev.convidados.size() - 6), e::tinta3(), e::tLegenda));
    }
    c->addChild(comIcone(s, "users", std::move(col)));
  }
  if (!ev.descricao.empty()) {
    c->addChild(comIcone(s, "align-left", frase(s, ev.descricao, e::tinta(), e::tCorpo, 8)));
  }
  if (!ev.origem.empty()) {
    // o link vai inteiro ao abridor do sistema; a Agenda não o interpreta
    c->addChild(comIcone(s, "file-text", pc::botao("Abrir origem", s, [url = ev.origem] {
      (void)net::openInBrowser(url);
    })));
  }
  c->addChild(comIcone(s, "calendar", frase(s, ev.agendaNome, e::tinta2(), e::tCorpo, 1)));
  return c;
}

NorvaldAgendaJanela::Rascunho NorvaldAgendaJanela::rascunhoDaCriacao() const {
  const auto fuso = m_servico->fuso();
  const auto f = ag::lerFrase(m_frase, m_criarDia);
  Rascunho r;
  r.agendaId = m_form.agendaId;
  r.titulo = f.titulo.empty() ? "(Sem título)" : f.titulo;
  r.local = m_form.local;
  r.origem = f.origem;
  const Dia dia = f.dia.value_or(m_criarDia);
  std::optional<ag::Trecho> t = m_criarTrecho;
  if (f.inicio) {
    t = ag::Trecho{*f.inicio, f.fim.value_or(*f.inicio + 60)};
  }
  if (t) {
    r.inicio = ag::paraInstante(fuso, dia, t->inicio);
    r.fim = ag::paraInstante(fuso, dia, t->fim);
  } else {
    r.diaInteiro = true;
    r.inicio = ag::paraInstante(fuso, dia, 0);
    r.fim = ag::paraInstante(fuso, dia + days(1), 0);
  }
  return r;
}

void NorvaldAgendaJanela::salvarCriacao() {
  if (m_form.agendaId.empty()) {
    m_form.erro = "Nenhuma agenda aceita eventos novos.";
    sujar(false, false, false, true);
    return;
  }
  const Rascunho r = rascunhoDaCriacao();
  fecharSobre();
  m_servico->criar(r);
}

std::unique_ptr<Flex> NorvaldAgendaJanela::escolhaDeAgenda(float s, float largura) {
  auto caixa = ui::row({.align = FlexAlign::Center, .wrap = true, .gap = e::rColado * s, .width = largura});
  for (const auto& a : m_servico->fonte().agendas()) {
    if (!a.editavel) continue;
    const Color cor = pc::corDe(a.cor);
    const bool sel = a.id == m_form.agendaId;
    auto paleta = norvald::paletas::cartao();
    paleta.selected = Button::ButtonStateColors{.bg = e::cartaoHover(), .border = fixedColorSpec(cor),
                                                .label = e::tinta()};
    auto b = ui::button({.selected = sel, .customPalette = paleta, .paddingH = e::rGrupo * s, .gap = e::rColado * s,
                         .radius = 12 * s, .height = 24 * s, .onClick = [this, id = a.id] {
                           depois([this, id] {
                             m_form.agendaId = id;
                             sujar(false, false, false, true);
                           });
                         }});
    b->addChild(ui::box({.width = 9 * s, .height = 9 * s, .configure = [cor, s](Box& x) {
                           x.setStyle(RoundedRectStyle{.fill = cor, .radius = Radii(5 * s)});
                         }}));
    b->addChild(ui::label({.text = a.nome, .fontSize = e::tLegenda * s, .color = sel ? e::tinta() : e::tinta2(),
                           .maxLines = 1}));
    caixa->addChild(std::move(b));
  }
  return caixa;
}

std::unique_ptr<Flex> NorvaldAgendaJanela::montarCriar(float s) {
  auto c = cartao(s, kLarguraBalao);
  c->addChild(ui::row({.align = FlexAlign::Center, .justify = FlexJustify::End},
                      pc::icone("x", s, [this] { depois([this] { fecharSobre(); }); }, "Fechar (Esc)")));
  const auto resumo = [this] {
    const Rascunho r = rascunhoDaCriacao();
    Evento ev;
    ev.inicio = r.inicio;
    ev.fim = r.fim;
    ev.diaInteiro = r.diaInteiro;
    return ag::quandoDoEvento(ev, m_servico->fuso()) + (r.diaInteiro ? " · dia inteiro" : "");
  };
  c->addChild(ui::input({.out = &m_focar, .value = m_frase, .placeholder = "Título (ou: dentista sexta 9h30)",
                         .fontSize = e::tSubtitulo * s, .controlHeight = 34 * s,
                         .onChange = [this, resumo](const std::string& t) {
                           m_frase = t;
                           if (m_resumo != nullptr) m_resumo->setText(resumo());
                           if (m_surface) m_surface->requestLayout();
                         },
                         .onSubmit = [this](const std::string& t) {
                           m_frase = t;
                           depois([this] { salvarCriacao(); });
                         }}));
  auto quando = frase(s, resumo(), e::tinta(), e::tCorpo, 2);
  m_resumo = quando.get();
  c->addChild(comIcone(s, "clock", std::move(quando)));
  c->addChild(comIcone(s, "map-pin",
                       ui::input({.value = m_form.local, .placeholder = "Adicionar local", .fontSize = e::tCorpo * s,
                                  .controlHeight = 28 * s, .frameVisible = false, .flexGrow = 1.0F,
                                  .onChange = [this](const std::string& t) { m_form.local = t; }})));
  c->addChild(comIcone(s, "calendar", escolhaDeAgenda(s, (kLarguraBalao - 72) * s)));
  if (!m_form.erro.empty()) {
    c->addChild(frase(s, m_form.erro, e::erro(), e::tLegenda));
  }
  c->addChild(ui::row({.align = FlexAlign::Center, .justify = FlexJustify::End, .gap = e::rGrupo * s},
                      pc::botao("Mais opções", s, [this] {
                        depois([this] { abrirEditor(std::nullopt, rascunhoDaCriacao()); });
                      }),
                      pc::botao("Salvar", s, [this] { depois([this] { salvarCriacao(); }); }, true)));
  return c;
}

void NorvaldAgendaJanela::refazerSobre(Renderer& renderer, float largura, float altura) {
  m_cartaoSobre = nullptr;
  m_resumo = nullptr;
  m_focar = nullptr;
  if (m_sobreNo != nullptr) {
    m_entrada.setFocus(nullptr);
    (void)m_cena->removeChild(m_sobreNo);
    m_sobreNo = nullptr;
  }
  if (m_sobre == Sobre::Nada) return;
  const float s = escala();
  auto fundo = ui::node({.width = largura, .height = altura, .zIndex = 10});
  if (m_sobre == Sobre::Pergunta || m_sobre == Sobre::Editor) {
    pc::caixa(fundo.get(), 0, 0, largura, altura, e::rgb(0x0a0f0c, e::claro() ? 0.25F : 0.45F), 14 * s);
  }
  std::unique_ptr<Flex> c;
  switch (m_sobre) {
  case Sobre::Balao:
    c = montarBalao(s);
    break;
  case Sobre::Criar:
    c = montarCriar(s);
    break;
  case Sobre::Editor:
    c = montarEditor(s, altura);
    break;
  case Sobre::Pergunta:
    c = montarPergunta(s);
    break;
  case Sobre::Nada:
    return;
  }
  Flex* cartaoNo = c.get();
  fundo->addChild(std::move(c));
  Node* no = m_cena->addChild(std::move(fundo));
  no->layout(renderer);
  const float cl = cartaoNo->width();
  const float ca = cartaoNo->height();
  float x = (largura - cl) / 2;
  float y = (altura - ca) / 2;
  if (m_sobre == Sobre::Editor) {
    // painel encostado à direita
    x = largura - cl - e::rGrupo * s;
    y = 48 * s;
  } else if (m_sobre != Sobre::Pergunta) {
    // ao lado do que foi clicado; sem lugar à direita, à esquerda
    x = m_ancora.x + m_ancora.largura + 8 * s;
    if (x + cl > largura - 8 * s) x = m_ancora.x - cl - 8 * s;
    x = std::clamp(x, 8 * s, std::max(8 * s, largura - cl - 8 * s));
    y = std::clamp(m_ancora.y, 48 * s, std::max(48 * s, altura - ca - 8 * s));
  }
  cartaoNo->setPosition(x, y);
  m_sobreNo = no;
  m_cartaoSobre = cartaoNo;
  m_surface->requestRedraw();
}

void NorvaldAgendaJanela::refazerDesfazer(Renderer& renderer, float largura, float altura) {
  if (!m_servico->apagando()) {
    if (m_desfazerNo != nullptr) {
      (void)m_cena->removeChild(m_desfazerNo);
      m_desfazerNo = nullptr;
    }
    return;
  }
  const float s = escala();
  if (m_desfazerNo == nullptr) {
    auto pilula = ui::row({.align = FlexAlign::Center, .gap = e::rBloco * s, .paddingV = e::rColado * s,
                           .paddingH = e::rBloco * s,
                           .configure = [](Flex& f) {
                             f.setFill(e::vidro(0.98F));
                             f.setBorder(e::linhaForte(), 1.0F);
                             f.setZIndex(20);
                           }});
    pilula->setRadius(18 * s);
    pilula->addChild(ui::label({.text = "Evento excluído", .fontSize = e::tCorpo * s, .color = e::tinta()}));
    pilula->addChild(pc::botao("Desfazer", s, [this] { depois([this] { m_servico->desfazer(); }); }, true));
    m_desfazerNo = m_cena->addChild(std::move(pilula));
  }
  m_desfazerNo->layout(renderer);
  m_desfazerNo->setPosition((largura - m_desfazerNo->width()) / 2, altura - m_desfazerNo->height() - 16 * s);
}
