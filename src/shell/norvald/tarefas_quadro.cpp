// "Em breve": o quadro de dias lado a lado.
#include "shell/norvald/tarefas_janela.h"

#include "shell/norvald/google_tarefas.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/norvald/tarefas_datas.h"
#include "shell/norvald/tarefas_marcas.h"
#include "shell/norvald/tarefas_pecas.h"
#include "ui/builders.h"

#include <format>

namespace e = norvald::estilo;
namespace tf = norvald::tarefas;
namespace pecas = norvald::tarefas::pecas;

void NorvaldTarefasJanela::refazerQuadro() {
  const float s = escala();
  const std::string hoje = tf::hojeIso();
  // m_alvo guarda o primeiro dia mostrado; vazio = hoje
  const std::string de = m_alvo.empty() ? hoje : m_alvo;

  const auto andar = [this, de, hoje](int dias) {
    const std::string novo = tf::somarDias(de, dias);
    m_alvo = novo <= hoje ? std::string{} : novo; // o passado está em Hoje › Atrasadas
    m_rolaQuadro.offset = 0.0F;
    sujar(false, true, false);
  };
  auto topo = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = e::rGrupo * s,
                       .paddingH = e::rCartao * s});
  std::string mes = std::format("{} de {}", tf::nomeDoMes(tf::mesDe(de)), tf::anoDe(de));
  if (!mes.empty()) mes[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(mes[0])));
  topo->addChild(ui::label({.text = mes, .fontSize = e::tTitulo * s, .fontWeight = FontWeight::SemiBold,
                            .color = e::tinta()}));
  topo->addChild(pecas::iconeBotao("chevron-left", s, [andar] { andar(-7); }, de > hoje));
  topo->addChild(pecas::chip("Hoje", false, s, [this] {
    m_alvo.clear();
    m_rolaQuadro.offset = 0.0F;
    sujar(false, true, false);
  }));
  topo->addChild(pecas::iconeBotao("chevron-right", s, [andar] { andar(7); }));
  m_centro->addChild(std::move(topo));
  m_centro->addChild(pecas::fio());

  auto rolagem = ui::scrollView({.state = &m_rolaQuadro, .orientation = ScrollOrientation::Horizontal,
                                 .scrollbarVisible = true, .viewportPaddingH = 0.0F, .viewportPaddingV = 0.0F,
                                 .flexGrow = 1.0F});
  Flex* faixa = rolagem->content();
  faixa->setDirection(FlexDirection::Horizontal);
  faixa->setAlign(FlexAlign::Start);
  faixa->setGap(e::rBloco * s);
  faixa->setPadding(e::rBloco * s, e::rCartao * s);

  for (const auto& d : tf::visaoProximos(m_servico->tarefas(), de, 10)) {
    auto col = ui::column({.align = FlexAlign::Stretch, .gap = e::rGrupo * s, .width = 240 * s});
    const int n = tf::diasEntre(hoje, d.iso);
    const std::string dia = n == 0 ? "Hoje" : n == 1 ? "Amanhã" : tf::nomeDoDia(tf::diaDaSemana(d.iso));
    auto cab = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s});
    cab->addChild(ui::label({.text = std::format("{} · {}", tf::diaCurto(d.iso), dia), .fontSize = e::tCorpo * s,
                             .fontWeight = FontWeight::SemiBold, .color = e::tinta()}));
    if (!d.tarefas.empty()) cab->addChild(pecas::texto(std::to_string(d.tarefas.size()), e::tLegenda * s, e::tinta3()));
    col->addChild(std::move(cab));

    for (const auto* t : d.tarefas) {
      const std::string id = t->id;
      const auto marcas = tf::lerMarcas(t->notas);
      m_ordem.push_back(id);
      auto paleta = norvald::paletas::cartao();
      paleta.selected = Button::ButtonStateColors{.bg = e::cobre(0.16F), .border = e::cobre(), .label = e::tinta()};
      auto cartao = ui::button({.selected = !id.empty() && (id == m_sel || id == m_detalheId),
                                .contentAlign = ButtonContentAlign::Start, .customPalette = paleta,
                                .paddingV = e::rGrupo * s, .paddingH = e::rGrupo * s, .gap = e::rGrupo * s,
                                .radius = e::raioControle * s, .onClick = [this, id] { abrirDetalhe(id); }});
      cartao->setAlign(FlexAlign::Start);
      cartao->addChild(pecas::circulo(marcas.prioridade, false, s, [this, id] { concluir(id); }));
      auto miolo = ui::column({.align = FlexAlign::Start, .gap = e::rColado * s, .flexGrow = 1.0F});
      miolo->addChild(ui::label({.text = t->titulo, .fontSize = e::tCorpo * s, .color = e::tinta(),
                                 .maxWidth = 190 * s, .maxLines = 3}));
      std::string meta = marcas.hora.empty() ? nomeDaLista(t->listaId) : marcas.hora + "  " + nomeDaLista(t->listaId);
      miolo->addChild(pecas::texto(meta, e::tLegenda * s, e::tinta3()));
      cartao->addChild(std::move(miolo));
      if (!id.empty()) m_linhas[id] = cartao.get();
      col->addChild(std::move(cartao));
    }
    auto mais = ui::row({.justify = FlexJustify::Start});
    const std::string iso = d.iso;
    mais->addChild(pecas::linkCobre("+ Adicionar tarefa", s, [this, iso] { abrirComposicao(iso); }));
    col->addChild(std::move(mais));
    faixa->addChild(std::move(col));
  }
  m_centro->addChild(std::move(rolagem));
}
