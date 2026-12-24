// A adição rápida: nome em linguagem natural, descrição e os chips do que foi entendido.
#include "shell/norvald/tarefas_janela.h"

#include "shell/norvald/google_tarefas.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/norvald/tarefas_datas.h"
#include "shell/norvald/tarefas_pecas.h"
#include "ui/builders.h"

#include <algorithm>
#include <format>

namespace e = norvald::estilo;
namespace tf = norvald::tarefas;
namespace pecas = norvald::tarefas::pecas;

void NorvaldTarefasJanela::refazerCompor(Flex& onde) {
  const float s = escala();
  onde.addChild(ui::row({.height = e::rGrupo * s}));
  auto caixa = ui::column({.align = FlexAlign::Stretch, .gap = e::rGrupo * s, .padding = e::rGrupo * s,
                           .fill = e::cartao(), .radius = e::raioCartao * s, .border = e::linha()});
  caixa->addChild(ui::input({.out = &m_campoNome,
                             .value = m_compor.texto,
                             .placeholder = "Nome da tarefa (ex.: pagar luz amanhã 9h p1 #Casa @rua)",
                             .fontSize = e::tSubtitulo * s,
                             .controlHeight = e::alturaBotao * s,
                             .frameVisible = false,
                             .onChange = [this](const std::string& t) {
                               m_compor.texto = t;
                               refazerPrevia();
                             },
                             .onSubmit = [this](const std::string&) { salvarComposicao(); }}));
  caixa->addChild(ui::input({.out = &m_campoDescricao,
                             .value = m_compor.descricao,
                             .placeholder = "Descrição",
                             .fontSize = e::tCorpo * s,
                             .controlHeight = e::alturaBotaoCompacto * s,
                             .frameVisible = false,
                             .onChange = [this](const std::string& t) { m_compor.descricao = t; },
                             .onSubmit = [this](const std::string&) { salvarComposicao(); }}));
  auto chips = ui::row({.align = FlexAlign::Center, .wrap = true, .gap = e::rGrupo * s});
  m_chips = chips.get();
  caixa->addChild(std::move(chips));
  caixa->addChild(pecas::fio());

  auto rodape = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s});
  // a lista: cada clique passa para a próxima (o que se escreveu com # vale mais)
  const std::string lista = !m_compor.listaId.empty() ? m_compor.listaId : listaDaVista();
  rodape->addChild(pecas::chip(nomeDaLista(lista), false, s, [this, lista] {
    const auto& l = m_servico->listas();
    auto it = std::ranges::find(l, lista, &norvald::ListaDeTarefas::id);
    if (l.empty()) return;
    const std::size_t i = it == l.end() ? 0 : (static_cast<std::size_t>(it - l.begin()) + 1) % l.size();
    m_compor.listaId = l[i].id;
    m_focarCompor = true;
    sujar(false, true, false);
  }, "hash"));
  rodape->addChild(ui::row({.height = 1.0F, .flexGrow = 1.0F}));
  rodape->addChild(ui::button({.text = "Cancelar", .fontSize = e::tCorpo * s,
                               .customPalette = norvald::paletas::botao(false), .paddingV = e::rColado * s,
                               .paddingH = e::rBloco * s, .radius = e::raioBotao * s,
                               .onClick = [this] { fecharComposicao(); }}));
  rodape->addChild(ui::button({.text = "Adicionar tarefa", .fontSize = e::tCorpo * s,
                               .customPalette = norvald::paletas::botao(true), .paddingV = e::rColado * s,
                               .paddingH = e::rBloco * s, .radius = e::raioBotao * s,
                               .onClick = [this] { salvarComposicao(); }}));
  caixa->addChild(std::move(rodape));
  onde.addChild(std::move(caixa));
  refazerPrevia();
}

void NorvaldTarefasJanela::refazerPrevia() {
  if (m_chips == nullptr) return;
  const float s = escala();
  limpar(m_chips);
  const tf::Frase f = fraseAtual();
  const std::string hoje = tf::hojeIso();

  const std::string data = !m_compor.data.empty() ? m_compor.data
                           : !f.data.empty()      ? f.data
                           : m_vista == Vista::Hoje ? hoje
                                                    : std::string{};
  std::string quando = data.empty() || data == "-" ? std::string("Data") : tf::rotuloData(data, hoje);
  if (!f.hora.empty()) quando += " " + f.hora;
  // clique: hoje → amanhã → daqui a uma semana → sem data
  m_chips->addChild(pecas::chip(quando, !data.empty() && data != "-", s, [this, data, hoje] {
    if (data.empty() || data == "-") m_compor.data = hoje;
    else if (data == hoje) m_compor.data = tf::somarDias(hoje, 1);
    else if (data == tf::somarDias(hoje, 1)) m_compor.data = tf::somarDias(hoje, 7);
    else m_compor.data = "-";
    m_focarCompor = true;
    sujar(false, true, false);
  }, "calendar"));

  const int p = m_compor.prioridade != 0 ? m_compor.prioridade : f.prioridade;
  m_chips->addChild(pecas::chip(p == 0 || p == 4 ? std::string("Prioridade") : std::format("P{}", p), p != 0 && p != 4,
                                s, [this, p] {
                                  m_compor.prioridade = p == 0 || p == 4 ? 1 : p + 1;
                                  m_focarCompor = true;
                                  sujar(false, true, false);
                                }, "flag"));
  for (const auto& etiqueta : f.etiquetas) {
    m_chips->addChild(pecas::chip(etiqueta, true, s, [] {}, "at"));
  }
  if (!f.listaId.empty()) {
    m_chips->addChild(pecas::chip(nomeDaLista(f.listaId), true, s, [] {}, "hash"));
  }
  if (m_surface != nullptr) m_surface->requestLayout();
}
