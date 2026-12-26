// A lateral das Tarefas: visões, listas do Google e etiquetas, com as contagens.
#include "shell/norvald/tarefas_janela.h"

#include "shell/norvald/google_tarefas.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/norvald/tarefas_datas.h"
#include "shell/norvald/tarefas_pecas.h"
#include "ui/builders.h"

#include <algorithm>

namespace e = norvald::estilo;
namespace tf = norvald::tarefas;
namespace pecas = norvald::tarefas::pecas;

void NorvaldTarefasJanela::refazerLateral() {
  m_sujoLateral = false;
  if (m_lateral == nullptr || m_servico == nullptr) return;
  // não refaz por baixo de quem está digitando o nome da lista nova
  if (m_campoLista != nullptr && focoDentro(m_lateral)) return;
  const float s = escala();
  limpar(m_lateral);
  m_campoLista = nullptr;

  auto paleta = norvald::paletas::navegacao();
  paleta.selected = Button::ButtonStateColors{.bg = e::cobre(0.16F), .border = e::transparente(), .label = e::tinta()};

  const auto item = [&](const char* glifo, std::string nome, int contagem, bool aqui, std::function<void()> acao) {
    auto b = ui::button({.glyph = std::string(glifo), .fontSize = e::tCorpo * s, .glyphSize = e::iBotao * s,
                         .selected = aqui, .contentAlign = ButtonContentAlign::Start, .customPalette = paleta,
                         .paddingV = e::rColado * s, .paddingH = e::rGrupo * s, .gap = e::rGrupo * s,
                         .radius = e::raioControle * s, .height = e::alturaBotao * s, .onClick = std::move(acao)});
    b->addChild(pecas::texto(std::move(nome), e::tCorpo * s, aqui ? e::tinta() : e::tinta2(), 1, 1.0F));
    if (contagem > 0) b->addChild(pecas::texto(std::to_string(contagem), e::tLegenda * s, e::tinta3()));
    m_lateral->addChild(std::move(b));
  };
  const auto titulo = [&](const char* nome, std::function<void()> mais) {
    auto linha = ui::row({.align = FlexAlign::Center, .paddingH = e::rGrupo * s, .height = 36 * s});
    linha->addChild(ui::label({.text = nome, .fontSize = e::tLegenda * s, .fontWeight = FontWeight::SemiBold,
                               .color = e::tinta3(), .flexGrow = 1.0F}));
    if (mais) linha->addChild(pecas::iconeBotao("plus", s, std::move(mais)));
    m_lateral->addChild(std::move(linha));
  };

  const auto& todas = m_servico->tarefas();
  const auto& listas = m_servico->listas();
  const std::string hoje = tf::hojeIso();
  const auto h = tf::visaoHoje(todas, hoje);
  const auto contar = [&](const std::string& id) { return static_cast<int>(tf::visaoLista(todas, id).size()); };

  item("inbox", "Entrada", listas.empty() ? 0 : contar(listas.front().id), m_vista == Vista::Entrada,
       [this] { irPara(Vista::Entrada); });
  item("calendar-event", "Hoje", static_cast<int>(h.atrasadas.size() + h.doDia.size()), m_vista == Vista::Hoje,
       [this] { irPara(Vista::Hoje); });
  item("layout-columns", "Em breve", 0, m_vista == Vista::EmBreve, [this] { irPara(Vista::EmBreve); });
  item("tag", "Filtros e etiquetas", 0, m_vista == Vista::Filtros, [this] { irPara(Vista::Filtros); });
  item("circle-check", "Concluídas", 0, m_vista == Vista::Concluidas, [this] { irPara(Vista::Concluidas); });

  titulo("Minhas listas", [this] {
    m_novaLista = true;
    m_focarNovaLista = true;
    sujar(true, false, false);
  });
  for (std::size_t i = 1; i < listas.size(); ++i) {
    const std::string id = listas[i].id;
    item("hash", listas[i].nome, contar(id), m_vista == Vista::Lista && m_alvo == id,
         [this, id] { irPara(Vista::Lista, id); });
  }
  if (m_novaLista) {
    m_lateral->addChild(ui::input({.out = &m_campoLista, .placeholder = "Nome da lista (Enter)",
                                   .fontSize = e::tCorpo * s, .controlHeight = e::alturaBotao * s,
                                   .onSubmit = [this](const std::string& nome) {
                                     const std::string n = nome;
                                     m_novaLista = false;
                                     m_entrada.setFocus(nullptr);
                                     m_servico->criarLista(n);
                                     sujar(true, false, false);
                                   }}));
  }

  const auto etiquetas = tf::etiquetasDe(todas);
  if (!etiquetas.empty()) titulo("Etiquetas", {});
  for (const auto& nome : etiquetas) {
    item("at", nome, static_cast<int>(tf::visaoEtiqueta(todas, nome).size()),
         m_vista == Vista::Etiqueta && m_alvo == nome, [this, nome] { irPara(Vista::Etiqueta, nome); });
  }

  m_lateral->addChild(ui::row({.height = e::rBloco * s}));
  item("refresh", "Google Tasks", 0, false, [this] { m_servico->atualizar(); });
}
