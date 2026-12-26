// Norvald OS: a troca de vista e as vistas de Mês e Programação (lista dos próximos) da Agenda.

#include "shell/norvald/agenda_janela.h"
#include "shell/norvald/agenda_pecas.h"
#include "ui/controls/flex.h"
#include "ui/controls/label.h"

#include <algorithm>
#include <cctype>
#include <format>

namespace e = norvald::estilo;
namespace ag = norvald::agenda;
namespace pc = norvald::agenda::pecas;
using std::chrono::days;

void NorvaldAgendaJanela::refazerVista(Renderer& renderer, float largura, float altura) {
  if (m_area == nullptr || largura <= 0 || altura <= 0) return;
  m_alvos.clear();
  m_colunas.clear();
  m_fantasma = nullptr;
  m_rolagem = nullptr;
  m_conteudoGrade = nullptr;
  if (m_vistaNo != nullptr) {
    (void)m_area->removeChild(m_vistaNo);
    m_vistaNo = nullptr;
  }
  m_visiveis = m_servico->entre(primeiroDiaVisivel(), ultimoDiaVisivel());
  if (m_foco >= static_cast<int>(m_visiveis.size())) m_foco = -1;
  auto vista = ui::node({.width = largura, .height = altura});
  Node* v = vista.get();
  m_vistaNo = m_area->addChild(std::move(vista));
  switch (m_vista) {
  case Vista::Semana:
    montarGrade(v, largura, altura, 7);
    break;
  case Vista::Dia:
    montarGrade(v, largura, altura, 1);
    break;
  case Vista::Mes:
    montarMes(v, largura, altura);
    break;
  case Vista::Programacao:
    montarProgramacao(v, largura, altura);
    break;
  }
  v->layout(renderer);
}

void NorvaldAgendaJanela::montarMes(Node* pai, float largura, float altura) {
  const float s = escala();
  const Dia ini = ag::inicioDaGradeDoMes(m_ref);
  const auto mes = ag::civil(m_ref).month();
  const Dia agora = hoje();
  const auto fuso = m_servico->fuso();
  const float cab = 24 * s;
  const float cl = largura / 7;
  const float ca = (altura - cab) / 6;
  const float linhaA = 18 * s;
  for (int i = 0; i < 7; ++i) {
    pc::texto(pai, cl * static_cast<float>(i), 5 * s, std::string(ag::diaCurto(static_cast<unsigned>(i))),
              e::tLegenda * s, e::tinta2(), cl, 1, FontWeight::Normal, TextAlign::Center);
  }
  const int cabem = std::max(1, static_cast<int>((ca - 28 * s) / linhaA));
  for (int k = 0; k < 42; ++k) {
    const Dia d = ini + days(k);
    const float x = cl * static_cast<float>(k % 7);
    const float y = cab + ca * static_cast<float>(k / 7);
    const bool fora = ag::civil(d).month() != mes;
    auto* cel = pc::caixa(pai, x, y, cl, ca, rgba(0, 0, 0, 0));
    m_alvos.push_back({Alvo::Tipo::Celula, cel, -1, d});
    pc::linha(pai, x, y, cl, 1);
    pc::linha(pai, x, y, 1, ca);
    const unsigned num = static_cast<unsigned>(ag::civil(d).day());
    const std::string rotulo = num == 1
        ? std::format("1 de {}.", std::string(ag::nomeDoMes(static_cast<unsigned>(ag::civil(d).month()))).substr(0, 3))
        : std::to_string(num);
    const float nl = num == 1 ? 66 * s : 22 * s;
    if (d == agora) {
      pc::caixa(pai, x + (cl - nl) / 2, y + 3 * s, nl, 22 * s, e::corDestaque(), 11 * s);
    }
    pc::texto(pai, x, y + 6 * s, rotulo, e::tLegenda * s,
              d == agora ? e::sobreDestaque() : (fora ? e::tinta3() : e::tinta()), cl, 1, FontWeight::Normal,
              TextAlign::Center);
    auto* numero = pc::caixa(pai, x + (cl - nl) / 2, y + 3 * s, nl, 22 * s, rgba(0, 0, 0, 0));
    m_alvos.push_back({Alvo::Tipo::IrParaDia, numero, -1, d});

    std::vector<int> doDia;
    for (std::size_t i = 0; i < m_visiveis.size(); ++i) {
      const auto faixa = ag::diasDoEvento(m_visiveis[i], fuso);
      if (d >= faixa.primeiro && d <= faixa.ultimo) doDia.push_back(static_cast<int>(i));
    }
    std::ranges::stable_sort(doDia, [&](int a, int b) {
      return m_visiveis[static_cast<std::size_t>(a)].diaInteiro && !m_visiveis[static_cast<std::size_t>(b)].diaInteiro;
    });
    const int total = static_cast<int>(doDia.size());
    const int mostra = total <= cabem ? total : std::max(0, cabem - 1);
    float ly = y + 27 * s;
    for (int i = 0; i < mostra; ++i, ly += linhaA) {
      const int idx = doDia[static_cast<std::size_t>(i)];
      const auto& ev = m_visiveis[static_cast<std::size_t>(idx)];
      const Color cor = pc::corDe(ev.cor);
      const std::string titulo = ev.titulo.empty() ? "(Sem título)" : ev.titulo;
      auto* linha = pc::caixa(pai, x + 3 * s, ly, cl - 6 * s, linhaA - 1 * s,
                              ev.diaInteiro ? cor : rgba(0, 0, 0, 0), 5 * s);
      if (ev.diaInteiro) {
        pc::texto(pai, x + 9 * s, ly + 1 * s, titulo, e::tLegenda * s, fixedColorSpec(pc::tinta(cor)), cl - 16 * s);
      } else {
        pc::caixa(pai, x + 7 * s, ly + 5 * s, 8 * s, 8 * s, cor, 4 * s);
        const auto h = ag::paraLocal(fuso, ev.inicio).minuto;
        pc::texto(pai, x + 20 * s, ly + 1 * s, ag::horaCurta(h) + " " + titulo, e::tLegenda * s,
                  fora ? e::tinta3() : e::tinta(), cl - 26 * s);
      }
      m_alvos.push_back({Alvo::Tipo::Evento, linha, idx, d});
    }
    if (total > mostra) {
      pc::texto(pai, x + 8 * s, ly + 1 * s, std::format("Mais {}", total - mostra), e::tLegenda * s, e::tinta2(),
                cl - 12 * s, 1, FontWeight::SemiBold);
      auto* mais = pc::caixa(pai, x + 3 * s, ly, cl - 6 * s, linhaA, rgba(0, 0, 0, 0));
      m_alvos.push_back({Alvo::Tipo::IrParaDia, mais, -1, d});
    }
  }
}

void NorvaldAgendaJanela::montarProgramacao(Node* pai, float largura, float altura) {
  const float s = escala();
  const Dia agora = hoje();
  const auto fuso = m_servico->fuso();
  const auto minusculo = [](std::string t) {
    std::ranges::transform(t, t.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return t;
  };
  const std::string alvo = minusculo(m_busca);
  auto rol = ui::scrollView({.out = &m_rolagem, .state = &m_rolagemLista, .scrollbarVisible = false,
                             .viewportPaddingH = 0.0F, .viewportPaddingV = 0.0F, .width = largura,
                             .height = altura});
  Flex* conteudo = m_rolagem->content();
  conteudo->setGap(0.0F);
  auto lista = ui::node({});
  Node* l = lista.get();
  const float margem = 20 * s;
  const float util = largura - 2 * margem;
  float y = 8 * s;
  const float linhaA = 30 * s;
  const Dia ultimo = ultimoDiaVisivel();
  int mostrados = 0;
  for (Dia d = m_ref; d <= ultimo && mostrados < 200; d += days(1)) {
    std::vector<int> doDia;
    for (std::size_t i = 0; i < m_visiveis.size(); ++i) {
      const auto& ev = m_visiveis[i];
      // o que começou antes aparece no primeiro dia da lista
      if (std::max(ag::diasDoEvento(ev, fuso).primeiro, m_ref) != d) continue;
      if (!alvo.empty() && minusculo(ev.titulo + " " + ev.local + " " + ev.descricao).find(alvo) == std::string::npos) {
        continue;
      }
      doDia.push_back(static_cast<int>(i));
    }
    if (doDia.empty()) continue;
    const auto c = ag::civil(d);
    pc::texto(l, margem, y + 3 * s, std::to_string(static_cast<unsigned>(c.day())), e::tTitulo * s,
              d == agora ? e::cobre() : e::tinta(), 30 * s);
    pc::texto(l, margem + 34 * s, y + 8 * s,
              std::format("{}, {}", std::string(ag::nomeDoMes(static_cast<unsigned>(c.month()))).substr(0, 3),
                          ag::diaCurto(ag::diaDaSemana(d))),
              e::tLegenda * s, e::tinta2(), 70 * s);
    auto* numero = pc::caixa(l, margem, y, 104 * s, linhaA, rgba(0, 0, 0, 0));
    m_alvos.push_back({Alvo::Tipo::IrParaDia, numero, -1, d});
    for (const int idx : doDia) {
      const auto& ev = m_visiveis[static_cast<std::size_t>(idx)];
      auto* linha = pc::caixa(l, margem + 110 * s, y + 1 * s, util - 110 * s, linhaA - 2 * s, rgba(0, 0, 0, 0), 8 * s);
      pc::caixa(l, margem + 118 * s, y + linhaA / 2 - 5 * s, 9 * s, 9 * s, pc::corDe(ev.cor), 5 * s);
      std::string quando = "Dia inteiro";
      if (!ev.diaInteiro) {
        quando = std::format("{} – {}", ag::horaCurta(ag::paraLocal(fuso, ev.inicio).minuto),
                             ag::horaCurta(ag::paraLocal(fuso, ev.fim).minuto));
      }
      pc::texto(l, margem + 136 * s, y + 7 * s, quando, e::tCorpo * s, e::tinta2(), 108 * s);
      std::string titulo = ev.titulo.empty() ? "(Sem título)" : ev.titulo;
      if (!ev.local.empty()) titulo += " · " + ev.local;
      pc::texto(l, margem + 254 * s, y + 7 * s, titulo, e::tCorpo * s, e::tinta(), util - 260 * s);
      m_alvos.push_back({Alvo::Tipo::Evento, linha, idx, d});
      y += linhaA;
      ++mostrados;
    }
    y += 8 * s;
    pc::linha(l, margem, y, util, 1);
    y += 8 * s;
  }
  if (mostrados == 0) {
    pc::texto(l, 0, 60 * s, alvo.empty() ? "Nada marcado nos próximos 45 dias." : "Nada encontrado.",
              e::tCorpo * s, e::tinta2(), largura, 1, FontWeight::Normal, TextAlign::Center);
    y = 100 * s;
  }
  l->setSize(largura, y);
  conteudo->addChild(std::move(lista));
  pai->addChild(std::move(rol));
}
