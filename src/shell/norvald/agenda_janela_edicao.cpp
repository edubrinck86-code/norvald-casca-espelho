// Norvald OS: o painel de edição da Agenda (título, quando, lugar, descrição, agenda; convidados só para ler).

#include "net/url_open.h"
#include "shell/norvald/agenda_janela.h"
#include "shell/norvald/agenda_pecas.h"
#include "ui/controls/flex.h"
#include "ui/controls/input.h"
#include "ui/controls/label.h"

#include <format>

namespace e = norvald::estilo;
namespace ag = norvald::agenda;
namespace pc = norvald::agenda::pecas;
using std::chrono::days;

namespace {
  constexpr float kLarguraEditor = 400.0F;

  std::string dataBr(ag::Dia d) {
    const auto c = ag::civil(d);
    return std::format("{:02}/{:02}/{}", static_cast<unsigned>(c.day()), static_cast<unsigned>(c.month()),
                       static_cast<int>(c.year()));
  }
} // namespace

void NorvaldAgendaJanela::abrirEditor(const std::optional<Evento>& original, const Rascunho& r) {
  const auto fuso = m_servico->fuso();
  m_temOriginal = original.has_value();
  if (original) m_evento = *original;
  const auto ini = ag::paraLocal(fuso, r.inicio);
  const auto fim = ag::paraLocal(fuso, r.fim);
  m_form = Formulario{};
  m_form.titulo = r.titulo == "(Sem título)" ? std::string{} : r.titulo;
  m_form.local = r.local;
  m_form.descricao = r.descricao;
  m_form.agendaId = r.agendaId;
  m_form.origem = r.origem;
  m_form.diaInteiro = r.diaInteiro;
  m_form.dataInicio = dataBr(ini.dia);
  // dia inteiro: o fim mostrado é o último dia (por dentro é exclusivo)
  m_form.dataFim = dataBr(r.diaInteiro ? fim.dia - days(1) : fim.dia);
  m_form.horaInicio = ag::horaCheia(r.diaInteiro ? 9 * 60 : ini.minuto);
  m_form.horaFim = ag::horaCheia(r.diaInteiro ? 10 * 60 : fim.minuto);
  m_sobre = Sobre::Editor;
  sujar(false, false, false, true);
}

std::optional<NorvaldAgendaJanela::Rascunho> NorvaldAgendaJanela::lerFormulario(std::string& erro) const {
  const auto fuso = m_servico->fuso();
  Rascunho r;
  r.agendaId = m_form.agendaId;
  r.titulo = m_form.titulo;
  r.local = m_form.local;
  r.descricao = m_form.descricao;
  r.origem = m_form.origem;
  r.diaInteiro = m_form.diaInteiro;
  const Dia base = m_temOriginal ? ag::paraLocal(fuso, m_evento.inicio).dia : m_ref;
  const auto d1 = ag::lerData(m_form.dataInicio, base);
  const auto d2 = ag::lerData(m_form.dataFim, base);
  if (!d1 || !d2) {
    erro = "Data no formato dia/mês/ano.";
    return std::nullopt;
  }
  if (r.diaInteiro) {
    if (*d2 < *d1) {
      erro = "O último dia vem antes do primeiro.";
      return std::nullopt;
    }
    r.inicio = ag::paraInstante(fuso, *d1, 0);
    r.fim = ag::paraInstante(fuso, *d2 + days(1), 0);
    return r;
  }
  const auto h1 = ag::lerHora(m_form.horaInicio);
  const auto h2 = ag::lerHora(m_form.horaFim);
  if (!h1 || !h2) {
    erro = "Hora no formato 15:00.";
    return std::nullopt;
  }
  r.inicio = ag::paraInstante(fuso, *d1, *h1);
  r.fim = ag::paraInstante(fuso, *d2, *h2);
  if (r.fim <= r.inicio) {
    erro = "O fim precisa ser depois do início.";
    return std::nullopt;
  }
  return r;
}

void NorvaldAgendaJanela::salvarEditor() {
  std::string erro;
  auto r = lerFormulario(erro);
  if (r && r->agendaId.empty()) {
    erro = "Escolha uma agenda.";
    r.reset();
  }
  if (!r) {
    m_form.erro = erro;
    sujar(false, false, false, true);
    return;
  }
  if (!m_temOriginal) {
    if (r->titulo.empty()) r->titulo = "(Sem título)";
    fecharSobre();
    m_servico->criar(*r);
    return;
  }
  aplicar(m_evento, *r);
}

std::unique_ptr<Flex> NorvaldAgendaJanela::montarEditor(float s, float altura) {
  auto c = ui::column({.align = FlexAlign::Stretch, .gap = e::rGrupo * s, .padding = e::rBloco * s,
                       .width = kLarguraEditor * s, .height = altura - 56 * s,
                       .configure = [s](Flex& f) {
                         f.setFill(e::vidro(0.99F));
                         f.setBorder(e::linhaForte(), 1.0F);
                         f.setRadius(14 * s);
                       }});
  c->addChild(ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s},
                      ui::label({.text = m_temOriginal ? "Editar evento" : "Novo evento",
                                 .fontSize = e::tSubtitulo * s, .fontWeight = FontWeight::SemiBold,
                                 .color = e::tinta(), .flexGrow = 1.0F}),
                      pc::icone("x", s, [this] { depois([this] { fecharSobre(); }); }, "Fechar (Esc)")));

  auto rolagem = ui::scrollView({.scrollbarVisible = false, .viewportPaddingH = 0.0F, .viewportPaddingV = 0.0F,
                                 .flexGrow = 1.0F});
  Flex* f = rolagem->content();
  f->setAlign(FlexAlign::Stretch);
  f->setGap(e::rGrupo * s);
  const auto rotulo = [&](const char* t) {
    f->addChild(ui::label({.text = t, .fontSize = e::tLegenda * s, .color = e::tinta3()}));
  };
  const auto campo = [&](std::string* valor, const char* dica, float largura) {
    ui::InputProps p{.value = *valor, .placeholder = std::string(dica), .fontSize = e::tCorpo * s,
                     .controlHeight = 30 * s,
                     .onChange = [valor](const std::string& t) { *valor = t; },
                     .onSubmit = [this, valor](const std::string& t) {
                       *valor = t;
                       depois([this] { salvarEditor(); });
                     }};
    if (largura > 0) p.width = largura * s;
    else p.flexGrow = 1.0F;
    return ui::input(std::move(p));
  };

  auto titulo = campo(&m_form.titulo, "Adicionar título", 0);
  m_focar = titulo.get();
  f->addChild(std::move(titulo));

  f->addChild(ui::row(
      {.align = FlexAlign::Center},
      ui::button({.text = "Dia inteiro", .glyph = m_form.diaInteiro ? "square-check" : "square",
                  .fontSize = e::tCorpo * s, .glyphSize = e::iBotao * s,
                  .customPalette = norvald::paletas::icone(), .gap = e::rGrupo * s, .radius = 8 * s,
                  .height = 28 * s, .onClick = [this] {
                    depois([this] {
                      m_form.diaInteiro = !m_form.diaInteiro;
                      sujar(false, false, false, true);
                    });
                  }})
  ));
  const auto quando = [&](const char* nome, std::string* data, std::string* hora) {
    rotulo(nome);
    auto linha = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s});
    linha->addChild(campo(data, "dd/mm/aaaa", 130));
    if (!m_form.diaInteiro) linha->addChild(campo(hora, "hh:mm", 80));
    f->addChild(std::move(linha));
  };
  quando("Começa", &m_form.dataInicio, &m_form.horaInicio);
  quando("Termina", &m_form.dataFim, &m_form.horaFim);

  rotulo("Local");
  f->addChild(campo(&m_form.local, "Adicionar local", 0));
  rotulo("Descrição");
  f->addChild(ui::input({.value = m_form.descricao, .placeholder = "Adicionar descrição", .fontSize = e::tCorpo * s,
                         .height = 100 * s,
                         .onChange = [this](const std::string& t) { m_form.descricao = t; },
                         .configure = [](Input& i) { i.setMultiline(true); }}));
  rotulo("Agenda");
  // evento que se repete não troca de agenda (moveria a série por engano)
  if (m_temOriginal && !m_evento.serieId.empty()) {
    f->addChild(ui::label({.text = m_evento.agendaNome, .fontSize = e::tCorpo * s, .color = e::tinta2()}));
  } else {
    f->addChild(escolhaDeAgenda(s, (kLarguraEditor - 2 * e::rBloco) * s));
  }
  if (!m_form.origem.empty()) {
    rotulo("Origem (fica só nesta máquina)");
    f->addChild(ui::row({.align = FlexAlign::Center}, pc::botao("Abrir origem", s, [url = m_form.origem] {
      (void)net::openInBrowser(url);
    })));
  }
  if (m_temOriginal && !m_evento.convidados.empty()) {
    rotulo("Convidados (só leitura; nada é enviado a eles)");
    for (const auto& g : m_evento.convidados) {
      f->addChild(ui::label({.text = g.nome, .fontSize = e::tCorpo * s, .color = e::tinta2(), .maxLines = 1}));
    }
  }
  c->addChild(std::move(rolagem));

  if (!m_form.erro.empty()) {
    c->addChild(ui::label({.text = m_form.erro, .fontSize = e::tLegenda * s, .color = e::erro(), .maxLines = 2}));
  }
  auto pe = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s});
  if (m_temOriginal) {
    pe->addChild(pc::botao("Excluir", s, [this] { depois([this] { apagar(m_evento); }); }));
  }
  pe->addChild(ui::row({.height = 1, .flexGrow = 1.0F}));
  pe->addChild(pc::botao("Cancelar", s, [this] { depois([this] { fecharSobre(); }); }));
  pe->addChild(pc::botao("Salvar", s, [this] { depois([this] { salvarEditor(); }); }, true));
  c->addChild(std::move(pe));
  return c;
}
