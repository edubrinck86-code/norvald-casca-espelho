// Norvald OS: a grade de Semana e Dia (cabeçalho dos dias, dia inteiro em cima, horas, eventos lado a lado e a
// linha de agora). Tudo em posição absoluta: a conta está em agenda_geometria.

#include "shell/norvald/agenda_janela.h"
#include "shell/norvald/agenda_pecas.h"
#include "ui/controls/flex.h"
#include "ui/controls/label.h"

#include <algorithm>
#include <format>

namespace e = norvald::estilo;
namespace ag = norvald::agenda;
namespace pc = norvald::agenda::pecas;
using std::chrono::days;

namespace {
  constexpr float kAlturaHora = 46.0F;
  constexpr float kColunaHoras = 52.0F;
  constexpr float kAlturaCabDias = 60.0F;
  constexpr float kAlturaBarraDia = 20.0F;
  constexpr int kMaxBarrasDia = 4;
} // namespace

void NorvaldAgendaJanela::montarGrade(Node* pai, float largura, float altura, int dias) {
  const float s = escala();
  const Dia primeiro = primeiroDiaVisivel();
  const Dia agora = hoje();
  const auto fuso = m_servico->fuso();
  const auto instante = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
  const float horas = kColunaHoras * s;
  const float colL = (largura - horas) / static_cast<float>(dias);
  const float H = kAlturaHora * s;
  const auto xDe = [&](int i) { return horas + colL * static_cast<float>(i); };

  // cabeçalho: fuso, dia da semana e número (clicar no número abre o dia)
  pc::texto(pai, 4 * s, kAlturaCabDias * s - 18 * s, ag::rotuloFuso(fuso, ag::paraInstante(fuso, primeiro, 12 * 60)),
            e::tLegenda * s * 0.85F, e::tinta3(), horas - 6 * s);
  for (int i = 0; i < dias; ++i) {
    const Dia d = primeiro + days(i);
    const bool eHoje = d == agora;
    const float cx = xDe(i) + colL / 2;
    pc::texto(pai, xDe(i), 5 * s, std::string(ag::diaCurto(ag::diaDaSemana(d))), e::tLegenda * s,
              eHoje ? e::cobre() : e::tinta2(), colL, 1, FontWeight::Normal, TextAlign::Center);
    if (eHoje) {
      pc::caixa(pai, cx - 17 * s, 23 * s, 34 * s, 34 * s, e::corDestaque(), 17 * s);
    }
    pc::texto(pai, xDe(i), 28 * s, std::to_string(static_cast<unsigned>(ag::civil(d).day())), e::tTitulo * s,
              eHoje ? e::sobreDestaque() : e::tinta(), colL, 1, FontWeight::Normal, TextAlign::Center);
    auto* toque = pc::caixa(pai, cx - 17 * s, 23 * s, 34 * s, 34 * s, rgba(0, 0, 0, 0));
    m_alvos.push_back({Alvo::Tipo::IrParaDia, toque, -1, d});
  }
  float y = kAlturaCabDias * s;
  pc::linha(pai, 0, y, largura, 1);

  // dia inteiro (e o que passa de um dia) em barras
  std::vector<ag::Barra> barras;
  std::vector<int> deQuem;
  for (std::size_t k = 0; k < m_visiveis.size(); ++k) {
    const auto& ev = m_visiveis[k];
    if (!ev.diaInteiro && ev.fim - ev.inicio < std::chrono::hours(24)) continue;
    const auto faixa = ag::diasDoEvento(ev, fuso);
    const int a = std::max(0, static_cast<int>((faixa.primeiro - primeiro).count()));
    const int b = std::min(dias - 1, static_cast<int>((faixa.ultimo - primeiro).count()));
    if (a > b) continue;
    barras.push_back({a, b});
    deQuem.push_back(static_cast<int>(k));
  }
  const auto faixas = ag::faixasDeBarras(barras);
  int linhas = 1;
  for (const int f : faixas) linhas = std::max(linhas, std::min(f + 1, kMaxBarrasDia));
  const float altTodo = static_cast<float>(linhas) * kAlturaBarraDia * s + 6 * s;
  for (int i = 0; i < dias; ++i) {
    auto* vazio = pc::caixa(pai, xDe(i), y + 1, colL, altTodo, rgba(0, 0, 0, 0));
    m_alvos.push_back({Alvo::Tipo::DiaTodo, vazio, -1, primeiro + days(i)});
    pc::linha(pai, xDe(i), y, 1, altTodo);
  }
  std::vector<int> escondidas(static_cast<std::size_t>(dias), 0);
  for (std::size_t b = 0; b < barras.size(); ++b) {
    if (faixas[b] >= kMaxBarrasDia) {
      for (int i = barras[b].primeiro; i <= barras[b].ultimo; ++i) ++escondidas[static_cast<std::size_t>(i)];
      continue;
    }
    const auto& ev = m_visiveis[static_cast<std::size_t>(deQuem[b])];
    const Color cor = pc::corDe(ev.cor);
    const float bx = xDe(barras[b].primeiro) + 3 * s;
    const float bl = colL * static_cast<float>(barras[b].ultimo - barras[b].primeiro + 1) - 6 * s;
    const float by = y + 3 * s + static_cast<float>(faixas[b]) * kAlturaBarraDia * s;
    auto* chip = pc::caixa(pai, bx, by, bl, (kAlturaBarraDia - 2) * s, cor, 5 * s);
    pc::texto(pai, bx + 6 * s, by + 1 * s, ev.titulo.empty() ? "(Sem título)" : ev.titulo, e::tLegenda * s,
              fixedColorSpec(pc::tinta(cor)), bl - 10 * s);
    m_alvos.push_back({Alvo::Tipo::Evento, chip, deQuem[b], primeiro + days(barras[b].primeiro)});
  }
  for (int i = 0; i < dias; ++i) {
    if (escondidas[static_cast<std::size_t>(i)] > 0) {
      const float my = y + altTodo - 14 * s;
      pc::texto(pai, xDe(i) + 6 * s, my, std::format("+{}", escondidas[static_cast<std::size_t>(i)]),
                e::tLegenda * s, e::tinta2(), colL - 8 * s, 1, FontWeight::SemiBold);
      auto* mais = pc::caixa(pai, xDe(i), my, 40 * s, 14 * s, rgba(0, 0, 0, 0));
      m_alvos.push_back({Alvo::Tipo::IrParaDia, mais, -1, primeiro + days(i)});
    }
  }
  y += altTodo;
  pc::linha(pai, 0, y, largura, 1);

  // a grade que rola
  const float altRol = std::max(60.0F, altura - y - 1);
  if (m_rolarParaCedo) {
    // 6h30 no alto, como no protótipo
    m_rolagemGrade.offset = std::min(6.5F * H, std::max(0.0F, 24 * H - altRol));
    m_rolarParaCedo = false;
  }
  auto rol = ui::scrollView({.out = &m_rolagem, .state = &m_rolagemGrade, .scrollbarVisible = false,
                             .viewportPaddingH = 0.0F, .viewportPaddingV = 0.0F, .width = largura,
                             .height = altRol, .configure = [y](ScrollView& r) { r.setPosition(0, y + 1); }});
  Flex* conteudo = m_rolagem->content();
  conteudo->setGap(0.0F);
  auto grade = ui::node({.width = largura, .height = 24 * H + 1});
  m_conteudoGrade = grade.get();
  Node* g = grade.get();
  for (int h = 1; h < 24; ++h) {
    const float hy = static_cast<float>(h) * H;
    pc::texto(g, 0, hy - 8 * s, std::format("{}h", h), e::tLegenda * s, e::tinta3(), horas - 8 * s, 1,
              FontWeight::Normal, TextAlign::End);
    pc::linha(g, horas, hy, largura - horas, 1);
  }

  for (int i = 0; i < dias; ++i) {
    const Dia d = primeiro + days(i);
    m_colunas.push_back({d, xDe(i), colL});
    if (d == agora) {
      pc::caixa(g, xDe(i), 0, colL, 24 * H, e::fioCor(0.03F, 0.03F));
    }
    auto* vazio = pc::caixa(g, xDe(i), 0, colL, 24 * H, rgba(0, 0, 0, 0));
    m_alvos.push_back({Alvo::Tipo::Coluna, vazio, -1, d});
    pc::linha(g, xDe(i), 0, 1, 24 * H);

    // os eventos com hora deste dia, cortados à meia-noite
    std::vector<ag::Trecho> trechos;
    std::vector<int> indices;
    for (std::size_t k = 0; k < m_visiveis.size(); ++k) {
      const auto& ev = m_visiveis[k];
      if (ev.diaInteiro || ev.fim - ev.inicio >= std::chrono::hours(24)) continue;
      const auto faixa = ag::diasDoEvento(ev, fuso);
      if (d < faixa.primeiro || d > faixa.ultimo) continue;
      const auto ini = ag::paraLocal(fuso, ev.inicio);
      const auto fim = ag::paraLocal(fuso, ev.fim);
      trechos.push_back({ini.dia == d ? ini.minuto : 0, fim.dia == d ? fim.minuto : ag::kMinutosDoDia});
      indices.push_back(static_cast<int>(k));
    }
    const auto colunas = ag::colunasSimultaneas(trechos, 23);
    for (std::size_t k = 0; k < trechos.size(); ++k) {
      const auto& ev = m_visiveis[static_cast<std::size_t>(indices[k])];
      const float larg = (colL - 4 * s) / static_cast<float>(colunas[k].total);
      const float ex = xDe(i) + 1 + larg * static_cast<float>(colunas[k].coluna);
      const float ey = ag::yDoMinuto(trechos[k].inicio, H);
      const float ea = std::max(ag::yDoMinuto(trechos[k].fim - trechos[k].inicio, H) - 2 * s, 18 * s);
      const float el = larg - 2 * s;
      Color cor = pc::corDe(ev.cor);
      if (ev.fim < instante) {
        // .passou: 60%, misturado no vidro (o texto continua inteiro)
        const Color f = e::corVidro(1.0F);
        cor = {cor.r * 0.6F + f.r * 0.4F, cor.g * 0.6F + f.g * 0.4F, cor.b * 0.6F + f.b * 0.4F, 1.0F};
      }
      pc::caixa(g, ex, ey, el + 1, ea + 1, e::rgb(0x000000, 0.28F), 6 * s); // .ag-ev: contorno escuro de 1 px
      auto* bloco = pc::caixa(g, ex + 0.5F, ey + 0.5F, el, ea, cor, 6 * s);
      const auto tinta = fixedColorSpec(pc::tinta(cor));
      const auto ini = ag::paraLocal(fuso, ev.inicio).minuto;
      const auto fim = ag::paraLocal(fuso, ev.fim).minuto;
      std::string quando = std::format("{} – {}", ag::horaCurta(ini), ag::horaCurta(fim));
      if (!ev.local.empty()) quando += " · " + ev.local;
      const std::string titulo = ev.titulo.empty() ? "(Sem título)" : ev.titulo;
      if (el > 16 * s) {
        if (ea >= 32 * s) {
          const int linhasTitulo = ea >= 58 * s && dias > 1 ? 2 : 1;
          auto* t = pc::texto(g, ex + 5 * s, ey + 2 * s, titulo, e::tLegenda * s, tinta, el - 8 * s, linhasTitulo,
                              FontWeight::SemiBold);
          t->measure(m_surface->renderTarget().renderer());
          pc::texto(g, ex + 5 * s, ey + 2 * s + t->height(), quando, e::tLegenda * s, tinta, el - 8 * s);
        } else {
          pc::texto(g, ex + 5 * s, ey + (ea - 15 * s) / 2, titulo + ", " + ag::horaCurta(ini), e::tLegenda * s,
                    tinta, el - 8 * s, 1, FontWeight::SemiBold);
        }
      }
      m_alvos.push_back({Alvo::Tipo::Evento, bloco, indices[k], d});
      if (ev.editavel && ea >= 24 * s && ag::paraLocal(fuso, ev.fim - std::chrono::seconds(1)).dia == d) {
        auto* borda = pc::caixa(g, ex, ey + ea - 7 * s, el, 8 * s, rgba(0, 0, 0, 0));
        m_alvos.push_back({Alvo::Tipo::Esticar, borda, indices[k], d});
      }
    }

    if (d == agora) {
      const float ay = ag::yDoMinuto(minutoAgora(), H);
      pc::caixa(g, xDe(i), ay - 1, colL, 2 * s, colorForRole(ColorRole::Error));
      pc::caixa(g, xDe(i) - 5 * s, ay - 5 * s, 10 * s, 10 * s, colorForRole(ColorRole::Error), 5 * s);
    }
  }
  conteudo->addChild(std::move(grade));
  pai->addChild(std::move(rol));
}
