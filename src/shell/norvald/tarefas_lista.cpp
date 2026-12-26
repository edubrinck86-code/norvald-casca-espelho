// O meio das Tarefas nas visões em lista: cabeçalho, seções, linhas e os estados (carregando, sem conta, vazio).
#include "shell/norvald/tarefas_janela.h"

#include "shell/norvald/esqueleto.h"
#include "shell/norvald/google_tarefas.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/padroes.h"
#include "shell/norvald/tarefas_datas.h"
#include "shell/norvald/tarefas_marcas.h"
#include "shell/norvald/tarefas_pecas.h"
#include "ui/builders.h"

#include <algorithm>
#include <format>

namespace e = norvald::estilo;
namespace tf = norvald::tarefas;
namespace pecas = norvald::tarefas::pecas;

namespace {

  constexpr float kLarguraTexto = 760.0F; // .tf-cont

  std::string quantas(std::size_t n) { return n == 1 ? std::string("1 tarefa") : std::format("{} tarefas", n); }

} // namespace

void NorvaldTarefasJanela::refazerCentro() {
  m_sujoCentro = false;
  if (m_centro == nullptr || m_servico == nullptr) return;
  const float s = escala();
  // quem estava escrevendo na adição rápida volta ao mesmo campo depois da repintura
  const bool noNome = m_campoNome != nullptr && focoDentro(m_campoNome);
  const bool naDescricao = m_campoDescricao != nullptr && focoDentro(m_campoDescricao);
  limpar(m_centro);
  m_linhas.clear();
  m_ordem.clear();
  m_campoNome = m_campoDescricao = nullptr;
  m_chips = nullptr;
  m_rolagemCentro = nullptr;
  if (noNome && m_compor.aberta) m_focarCompor = true;
  if (naDescricao && m_compor.aberta) m_focarDescricao = true;

  using Situacao = norvald::GoogleTarefas::Situacao;
  const bool semNada = !m_servico->lido();
  if (m_vista == Vista::EmBreve && !semNada) {
    refazerQuadro();
    return;
  }

  auto rolagem = ui::scrollView({.out = &m_rolagemCentro, .state = &m_rolaCentro, .scrollbarVisible = true,
                                 .viewportPaddingH = e::rColado * s, .viewportPaddingV = 0.0F, .flexGrow = 1.0F});
  rolagem->setScrollbarInsetV(e::rBloco * s); // não encosta no canto redondo da janela
  Flex* area = rolagem->content();
  area->setAlign(FlexAlign::Center);
  auto coluna = ui::column({.align = FlexAlign::Stretch, .gap = 0.0F, .paddingV = e::rBloco * s,
                            .paddingH = e::rCartao * s, .width = std::min(kLarguraTexto * s, std::max(1.0F, m_larguraCentro - 2 * e::rColado * s))});
  Flex* c = coluna.get();

  const std::string hoje = tf::hojeIso();
  const auto& todas = m_servico->tarefas();
  const auto& listas = m_servico->listas();

  std::string titulo;
  switch (m_vista) {
  case Vista::Entrada: titulo = "Entrada"; break;
  case Vista::Hoje: titulo = "Hoje"; break;
  case Vista::EmBreve: titulo = "Em breve"; break;
  case Vista::Filtros: titulo = "Filtros e etiquetas"; break;
  case Vista::Etiqueta: titulo = "@" + m_alvo; break;
  case Vista::Lista: titulo = nomeDaLista(m_alvo); break;
  case Vista::Prioridade1: titulo = "Prioridade 1"; break;
  case Vista::SemData: titulo = "Sem data"; break;
  case Vista::Concluidas: titulo = "Concluídas"; break;
  case Vista::Busca: titulo = "Busca"; break;
  }
  c->addChild(ui::label({.text = titulo, .fontSize = e::tDisplay * s, .fontFamily = std::string(e::fonteSerifa),
                         .color = e::tinta(), .maxLines = 1}));
  c->addChild(ui::row({.height = e::rGrupo * s}));

  const auto aviso = [&](norvald::padroes::Tom tom, const std::string& t, const std::string& oQue) {
    c->addChild(norvald::padroes::aviso(tom, t, oQue, s));
    c->addChild(ui::row({.height = e::rGrupo * s}));
  };
  const auto situacao = m_servico->situacao();
  if (situacao == Situacao::SemConta) {
    aviso(norvald::padroes::Tom::Atencao, "Sem conta Google",
          "Entre com a conta em Configurações › Contas e ligue Tarefas.");
  } else if (situacao == Situacao::SemRede) {
    aviso(norvald::padroes::Tom::Atencao, "Sem internet",
          semNada ? "As tarefas aparecem quando a conexão voltar." : "Mostrando a última leitura do Google.");
  } else if (!m_servico->erro().empty()) {
    aviso(norvald::padroes::Tom::Erro, "O Google não respondeu", m_servico->erro());
  }
  if (!m_servico->falhaDeEscrita().empty()) {
    aviso(norvald::padroes::Tom::Erro, "A mudança não foi salva", m_servico->falhaDeEscrita());
  }

  const auto secao = [&](const std::string& nome, std::size_t n, std::unique_ptr<Node> acao) {
    c->addChild(ui::row({.height = e::rBloco * s}));
    auto linha = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .height = e::alturaBotaoCompacto * s});
    linha->addChild(ui::label({.text = nome, .fontSize = e::tCorpo * s, .fontWeight = FontWeight::SemiBold,
                               .color = e::tinta()}));
    linha->addChild(pecas::texto(std::to_string(n), e::tCorpo * s, e::tinta3()));
    linha->addChild(ui::row({.height = 1.0F, .flexGrow = 1.0F}));
    if (acao) linha->addChild(std::move(acao));
    c->addChild(std::move(linha));
    c->addChild(pecas::fio());
  };
  const auto linhas = [&](const tf::Lista& l, bool mostrarLista) {
    for (const auto* t : l) {
      m_ordem.push_back(t->id);
      c->addChild(linhaDaTarefa(*t, mostrarLista));
      c->addChild(pecas::fio());
    }
  };
  const auto vazio = [&](const std::string& t, const std::string& sub) {
    auto caixa = ui::column({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = 48 * s});
    caixa->addChild(ui::glyph({.glyph = "circle-check", .glyphSize = 32 * s, .color = e::tinta3()}));
    caixa->addChild(pecas::texto(t, e::tSubtitulo * s, e::tinta()));
    caixa->addChild(pecas::texto(sub, e::tCorpo * s, e::tinta2(), 2));
    c->addChild(std::move(caixa));
  };
  // "+ Adicionar tarefa" no fim da visão, ou a caixa de composição no lugar dele
  const auto compor = [&] {
    if (m_compor.aberta) {
      refazerCompor(*c);
      return;
    }
    c->addChild(ui::row({.height = e::rGrupo * s}));
    auto linha = ui::row({.justify = FlexJustify::Start});
    linha->addChild(pecas::linkCobre("+ Adicionar tarefa", s, [this] { abrirComposicao(); }));
    c->addChild(std::move(linha));
  };

  if (semNada) {
    if (m_servico->erro().empty()) c->addChild(norvald::esqueletoLista(5, s));
  } else {
    switch (m_vista) {
    case Vista::Hoje: {
      const auto h = tf::visaoHoje(todas, hoje);
      const std::size_t n = h.atrasadas.size() + h.doDia.size();
      c->addChild(pecas::texto(quantas(n), e::tLegenda * s, e::tinta2()));
      if (!h.atrasadas.empty()) {
        secao("Atrasadas", h.atrasadas.size(),
              pecas::linkCobre("Reagendar", s, [this] { reagendarAtrasadas(); }));
        linhas(h.atrasadas, true);
      }
      if (n == 0) {
        vazio("Nada para hoje", "Aperte N para anotar uma tarefa.");
      } else {
        secao(std::format("{} · Hoje · {}", tf::diaCurto(hoje), tf::nomeDoDia(tf::diaDaSemana(hoje))),
              h.doDia.size(), nullptr);
        linhas(h.doDia, true);
      }
      compor();
      break;
    }
    case Vista::Entrada:
    case Vista::Lista: {
      const std::string id = m_vista == Vista::Lista ? m_alvo : (listas.empty() ? std::string{} : listas.front().id);
      const auto l = tf::visaoLista(todas, id);
      c->addChild(pecas::texto(quantas(l.size()), e::tLegenda * s, e::tinta2()));
      c->addChild(ui::row({.height = e::rGrupo * s}));
      c->addChild(pecas::fio());
      linhas(l, false);
      if (l.empty()) vazio("Lista vazia", "Aperte N para anotar a primeira.");
      compor();
      break;
    }
    case Vista::Etiqueta:
    case Vista::Prioridade1:
    case Vista::SemData:
    case Vista::Busca: {
      const auto l = m_vista == Vista::Etiqueta      ? tf::visaoEtiqueta(todas, m_alvo)
                     : m_vista == Vista::Prioridade1 ? tf::visaoPrioridade(todas, 1)
                     : m_vista == Vista::SemData
                         ? tf::visaoSemData(todas)
                         : tf::visaoBusca(todas, m_servico->concluidasAntigas(), m_busca);
      c->addChild(pecas::texto(quantas(l.size()), e::tLegenda * s, e::tinta2()));
      c->addChild(ui::row({.height = e::rGrupo * s}));
      c->addChild(pecas::fio());
      linhas(l, true);
      if (l.empty()) vazio("Nada encontrado", "Nenhuma tarefa aqui.");
      break;
    }
    case Vista::Concluidas: {
      const auto dias = tf::visaoConcluidas(todas, m_servico->concluidasAntigas());
      c->addChild(pecas::texto("Últimos 30 dias", e::tLegenda * s, e::tinta2()));
      for (const auto& d : dias) {
        secao(std::format("{} · {}", tf::diaCurto(d.iso),
                          d.iso == hoje ? "Hoje" : tf::nomeDoDia(tf::diaDaSemana(d.iso))),
              d.tarefas.size(), nullptr);
        linhas(d.tarefas, true);
      }
      if (dias.empty()) vazio("Nada concluído ainda", "O que você marcar aparece aqui.");
      break;
    }
    case Vista::Filtros: {
      const auto filtro = [&](const char* glifo, std::string nome, std::size_t n, std::function<void()> acao) {
        auto b = pecas::chip(std::move(nome) + "  " + std::to_string(n), false, s, std::move(acao), glifo);
        auto linha = ui::row({.justify = FlexJustify::Start, .paddingV = e::rColado * s});
        linha->addChild(std::move(b));
        c->addChild(std::move(linha));
      };
      secao("Meus filtros", 2, nullptr);
      filtro("flag", "Prioridade 1", tf::visaoPrioridade(todas, 1).size(), [this] { irPara(Vista::Prioridade1); });
      filtro("calendar", "Sem data", tf::visaoSemData(todas).size(), [this] { irPara(Vista::SemData); });
      const auto nomes = tf::etiquetasDe(todas);
      secao("Etiquetas", nomes.size(), nullptr);
      for (const auto& nome : nomes) {
        filtro("at", nome, tf::visaoEtiqueta(todas, nome).size(), [this, nome] { irPara(Vista::Etiqueta, nome); });
      }
      break;
    }
    case Vista::EmBreve: break;
    }
  }

  area->addChild(std::move(coluna));
  m_centro->addChild(std::move(rolagem));
  // a escolhida pelo teclado nunca fica fora da tela
  if (const auto it = m_linhas.find(m_sel); it != m_linhas.end() && m_rolagemCentro != nullptr) {
    m_rolagemCentro->requestScrollIntoView(it->second);
  }
}

std::unique_ptr<Node> NorvaldTarefasJanela::linhaDaTarefa(const norvald::Tarefa& t, bool mostrarLista) {
  const float s = escala();
  const std::string hoje = tf::hojeIso();
  const auto marcas = tf::lerMarcas(t.notas);
  const std::string id = t.id;
  const bool aqui = !id.empty() && (id == m_sel || id == m_detalheId);

  Button::ButtonPalette paleta;
  paleta.normal = {.bg = e::transparente(), .border = e::transparente(), .label = e::tinta()};
  paleta.hover = {.bg = e::navHover(), .border = e::transparente(), .label = e::tinta()};
  paleta.pressed = paleta.hover;
  paleta.disabled = paleta.normal;
  paleta.selected = Button::ButtonStateColors{.bg = e::cobre(0.16F), .border = e::transparente(), .label = e::tinta()};

  auto linha = ui::button({.selected = aqui, .contentAlign = ButtonContentAlign::Start, .customPalette = paleta,
                           .paddingV = e::rGrupo * s, .paddingH = e::rGrupo * s, .gap = e::rGrupo * s,
                           .radius = 8 * s, .onClick = [this, id] { abrirDetalhe(id); }});
  linha->setAlign(FlexAlign::Start);
  if (!t.pai.empty()) linha->addChild(ui::row({.width = e::rCartao * s, .height = 1.0F}));
  linha->addChild(pecas::circulo(marcas.prioridade, t.feita, s, [this, id] { concluir(id); }));

  auto miolo = ui::column({.align = FlexAlign::Stretch, .gap = e::rColado * s, .flexGrow = 1.0F});
  miolo->addChild(pecas::texto(t.titulo, e::tCorpo * s, t.feita ? e::tinta3() : e::tinta(), 2));
  std::string descricao = tf::textoDasNotas(t.notas);
  std::ranges::replace(descricao, '\n', ' ');
  if (!descricao.empty()) miolo->addChild(pecas::texto(descricao, e::tLegenda * s, e::tinta2()));

  auto meta = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s});
  bool temMeta = false;
  const auto dado = [&](const char* glifo, std::string texto, ColorSpec cor) {
    auto par = ui::row({.align = FlexAlign::Center, .gap = e::rColado * s});
    if (glifo != nullptr) par->addChild(ui::glyph({.glyph = glifo, .glyphSize = 12 * s, .color = cor}));
    par->addChild(pecas::texto(std::move(texto), e::tLegenda * s, cor));
    meta->addChild(std::move(par));
    temMeta = true;
  };
  if (!t.vence.empty() || !marcas.hora.empty()) {
    std::string quando = t.vence.empty() ? std::string{} : tf::rotuloData(t.vence, hoje);
    if (!marcas.hora.empty()) quando += (quando.empty() ? "" : " ") + marcas.hora;
    dado("calendar", quando, t.vence.empty() || t.feita ? e::tinta2() : pecas::corData(t.vence, hoje));
  }
  const auto filhas = tf::subtarefasDe(m_servico->tarefas(), t.id);
  if (!filhas.empty()) {
    const auto feitas = std::ranges::count_if(filhas, [](const norvald::Tarefa* f) { return f->feita; });
    dado("subtask", std::format("{}/{}", feitas, filhas.size()), e::tinta2());
  }
  for (const auto& etiqueta : marcas.etiquetas) dado(nullptr, "@" + etiqueta, e::tinta2());
  if (temMeta) miolo->addChild(std::move(meta));
  linha->addChild(std::move(miolo));

  if (mostrarLista) linha->addChild(pecas::texto(nomeDaLista(t.listaId) + "  #", e::tLegenda * s, e::tinta3()));
  if (!id.empty()) m_linhas[id] = linha.get();
  return linha;
}
