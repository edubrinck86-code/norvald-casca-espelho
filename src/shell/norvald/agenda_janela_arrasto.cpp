// Norvald OS: criar arrastando na grade, mover e esticar eventos (passo de 15 minutos) e o clique que abre.

#include "shell/norvald/agenda_janela.h"
#include "shell/norvald/agenda_pecas.h"
#include "ui/controls/label.h"

#include <cmath>
#include <format>

namespace e = norvald::estilo;
namespace ag = norvald::agenda;
namespace pc = norvald::agenda::pecas;

namespace {
  constexpr float kAlturaHora = 46.0F; // a mesma da grade

  int duracaoEmMinutos(const ag::Evento& ev) {
    return static_cast<int>(std::chrono::duration_cast<std::chrono::minutes>(ev.fim - ev.inicio).count());
  }
} // namespace

NorvaldAgendaJanela::Ancora NorvaldAgendaJanela::ancoraDe(const Node* no) const {
  Ancora a;
  if (no != nullptr) {
    Node::absolutePosition(no, a.x, a.y);
    a.largura = no->width();
  }
  return a;
}

bool NorvaldAgendaJanela::apertar(float x, float y) {
  const Alvo* alvo = alvoEm(x, y);
  if (alvo == nullptr) return false;
  Arrasto a{.alvo = *alvo, .x0 = x, .y0 = y, .diaAtual = alvo->dia};
  if (m_conteudoGrade != nullptr) {
    float gx = 0, gy = 0;
    Node::absolutePosition(m_conteudoGrade, gx, gy);
    a.minutoApertado = ag::minutoDoY(y - gy, kAlturaHora * escala());
  }
  if (alvo->tipo == Alvo::Tipo::Coluna) {
    a.tipo = Arrasto::Tipo::Criar;
    const int ini = std::min(ag::arredondarAbaixo(a.minutoApertado, 30), ag::kMinutosDoDia - 60);
    a.trecho = {ini, ini + 60};
  } else if (alvo->tipo == Alvo::Tipo::Esticar) {
    a.tipo = Arrasto::Tipo::Esticar;
  } else {
    a.tipo = Arrasto::Tipo::Mover;
  }
  if (alvo->evento >= 0) {
    const auto& ev = m_visiveis[static_cast<std::size_t>(alvo->evento)];
    const auto ini = ag::paraLocal(m_servico->fuso(), ev.inicio);
    a.trecho = {ini.minuto, ini.minuto + duracaoEmMinutos(ev)};
  }
  m_arrasto = a;
  return true;
}

void NorvaldAgendaJanela::arrastar(float x, float y) {
  if (!m_arrasto) return;
  auto& a = *m_arrasto;
  const float s = escala();
  if (!a.andou && std::hypot(x - a.x0, y - a.y0) <= 5 * s) return;
  if (a.alvo.tipo == Alvo::Tipo::IrParaDia || a.alvo.tipo == Alvo::Tipo::DiaTodo) return;
  if (a.alvo.evento >= 0 && !m_visiveis[static_cast<std::size_t>(a.alvo.evento)].editavel) return;
  if (m_vista == Vista::Programacao || (m_vista == Vista::Mes && a.alvo.evento < 0)) return;
  a.andou = true;

  if (m_vista == Vista::Mes) {
    if (const Alvo* sob = alvoEm(x, y); sob != nullptr) {
      a.diaAtual = sob->dia;
    }
    desenharFantasma();
    return;
  }
  if (m_conteudoGrade == nullptr) return;
  float gx = 0, gy = 0;
  Node::absolutePosition(m_conteudoGrade, gx, gy);
  const int minuto = ag::minutoDoY(y - gy, kAlturaHora * s);
  if (a.tipo == Arrasto::Tipo::Criar) {
    a.trecho = ag::arrastoCriar(a.minutoApertado, minuto);
  } else {
    const auto& ev = m_visiveis[static_cast<std::size_t>(a.alvo.evento)];
    // o que está em barra (dia inteiro) não se arrasta na grade
    if (ev.diaInteiro || ev.fim - ev.inicio >= std::chrono::hours(24)) {
      a.andou = false;
      return;
    }
    const auto ini = ag::paraLocal(m_servico->fuso(), ev.inicio);
    const ag::Trecho original{ini.minuto, ini.minuto + duracaoEmMinutos(ev)};
    const int delta = minuto - a.minutoApertado;
    if (a.tipo == Arrasto::Tipo::Esticar) {
      a.trecho = ag::arrastoEsticar(original, delta);
    } else {
      a.trecho = ag::arrastoMover(original, delta);
      for (const auto& c : m_colunas) {
        if (x - gx >= c.x && x - gx < c.x + c.largura) a.diaAtual = c.dia;
      }
    }
  }
  desenharFantasma();
}

void NorvaldAgendaJanela::desenharFantasma() {
  if (!m_arrasto || m_vistaNo == nullptr) return;
  const float s = escala();
  const auto& a = *m_arrasto;
  Node* pai = m_vista == Vista::Mes ? m_vistaNo : m_conteudoGrade;
  if (pai == nullptr) return;
  if (m_fantasma != nullptr) {
    (void)pai->removeChild(m_fantasma);
    m_fantasma = nullptr;
  }
  auto no = ui::node({.zIndex = 5});
  const Evento* ev = a.alvo.evento >= 0 ? &m_visiveis[static_cast<std::size_t>(a.alvo.evento)] : nullptr;
  const Color cor = ev != nullptr ? pc::corDe(ev->cor) : e::corDestaque();
  const std::string nome = ev != nullptr && !ev->titulo.empty() ? ev->titulo : std::string("(Sem título)");
  if (m_vista == Vista::Mes) {
    for (const auto& alvo : m_alvos) {
      if (alvo.tipo == Alvo::Tipo::Celula && alvo.dia == a.diaAtual) {
        pc::caixa(no.get(), alvo.no->x() + 2, alvo.no->y() + 2, alvo.no->width() - 4, alvo.no->height() - 4,
                  {cor.r, cor.g, cor.b, 0.30F}, 8 * s);
      }
    }
  } else {
    const float H = kAlturaHora * s;
    for (const auto& c : m_colunas) {
      if (c.dia != a.diaAtual) continue;
      const float y = ag::yDoMinuto(a.trecho.inicio, H);
      const float alt = std::max(ag::yDoMinuto(a.trecho.fim - a.trecho.inicio, H) - 2 * s, 18 * s);
      pc::caixa(no.get(), c.x + 2, y, c.largura - 6 * s, alt, cor, 6 * s);
      const auto horas = std::format("{} – {}", ag::horaCheia(a.trecho.inicio), ag::horaCheia(a.trecho.fim));
      const auto tinta = fixedColorSpec(pc::tinta(cor));
      if (alt >= 32 * s) {
        pc::texto(no.get(), c.x + 7 * s, y + 2 * s, nome, e::tLegenda * s, tinta, c.largura - 14 * s, 1,
                  FontWeight::SemiBold);
        pc::texto(no.get(), c.x + 7 * s, y + 17 * s, horas, e::tLegenda * s, tinta, c.largura - 14 * s);
      } else {
        pc::texto(no.get(), c.x + 7 * s, y + 1 * s, horas, e::tLegenda * s, tinta, c.largura - 14 * s);
      }
    }
  }
  m_fantasma = pai->addChild(std::move(no));
  if (m_surface) m_surface->requestLayout();
}

void NorvaldAgendaJanela::soltar(float x, float y) {
  if (!m_arrasto) return;
  const Arrasto a = *m_arrasto;
  const auto fuso = m_servico->fuso();
  const float s = escala();
  // a âncora é lida antes de a vista se refazer
  Ancora ancora = ancoraDe(a.alvo.no);
  if (a.alvo.tipo == Alvo::Tipo::Coluna) ancora.y = (a.andou ? std::min(y, a.y0) : a.y0) - 40 * s;
  m_arrasto.reset();

  // o bloco marcado continua na grade enquanto se escreve
  const auto criarMarcado = [&](ag::Trecho t) {
    abrirCriar(a.alvo.dia, t, ancora);
    m_arrasto = a;
    m_arrasto->trecho = t;
    desenharFantasma();
    m_arrasto.reset();
    m_sujoVista = false;
  };

  if (!a.andou) {
    switch (a.alvo.tipo) {
    case Alvo::Tipo::Evento:
    case Alvo::Tipo::Esticar:
      m_foco = a.alvo.evento;
      abrirBalao(m_visiveis[static_cast<std::size_t>(a.alvo.evento)], ancora);
      break;
    case Alvo::Tipo::IrParaDia:
      irParaDia(a.alvo.dia, true);
      break;
    case Alvo::Tipo::DiaTodo:
      abrirCriar(a.alvo.dia, std::nullopt, ancora);
      break;
    case Alvo::Tipo::Celula:
      abrirCriar(a.alvo.dia, ag::Trecho{9 * 60, 10 * 60}, ancora);
      break;
    case Alvo::Tipo::Coluna:
      criarMarcado(a.trecho);
      break;
    }
    return;
  }

  if (a.tipo == Arrasto::Tipo::Criar) {
    criarMarcado(a.trecho);
    return;
  }
  sujar(false, false, true, false);
  if (a.alvo.evento < 0) return;
  const Evento ev = m_visiveis[static_cast<std::size_t>(a.alvo.evento)];
  if (!ev.editavel) return;
  Rascunho r = ag::rascunhoDe(ev);
  const auto ini = ag::paraLocal(fuso, ev.inicio);
  const auto desvio = a.diaAtual - a.alvo.dia;
  if (m_vista == Vista::Mes) {
    // no mês muda só o dia: a hora de parede fica
    const auto fim = ag::paraLocal(fuso, ev.fim);
    r.inicio = ag::paraInstante(fuso, ini.dia + desvio, ini.minuto);
    r.fim = ag::paraInstante(fuso, fim.dia + desvio, fim.minuto);
  } else if (a.tipo == Arrasto::Tipo::Esticar) {
    r.fim = ev.inicio + std::chrono::minutes(a.trecho.fim - a.trecho.inicio);
  } else {
    r.inicio = ag::paraInstante(fuso, ini.dia + desvio, a.trecho.inicio);
    r.fim = r.inicio + (ev.fim - ev.inicio);
  }
  static_cast<void>(x);
  aplicar(ev, r);
}
