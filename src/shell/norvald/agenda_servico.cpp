#include "shell/norvald/agenda_servico.h"

#include <algorithm>

namespace norvald::agenda {

  Servico::Servico(std::unique_ptr<Fonte> fonte, Fuso fuso) : m_fonte(std::move(fonte)), m_fuso(fuso) {
    m_fonte->aoMudar([this] { avisar(); });
  }

  std::vector<Evento> Servico::entre(Dia primeiro, Dia ultimo) const {
    std::vector<Evento> saida;
    for (auto& e : m_fonte->eventos()) {
      if (m_escondidas.contains(e.agendaId)) {
        continue;
      }
      if (m_pendente
          && (e.id == m_pendente->evento.id
              || (m_pendente->alcance == Alcance::Todos && !m_pendente->evento.serieId.empty()
                  && e.serieId == m_pendente->evento.serieId))) {
        continue;
      }
      const auto dias = diasDoEvento(e, m_fuso);
      if (dias.ultimo < primeiro || dias.primeiro > ultimo) {
        continue;
      }
      if (const auto* origem = m_origens.de(e.id)) {
        e.origem = *origem;
      }
      saida.push_back(std::move(e));
    }
    std::ranges::stable_sort(saida, [this](const Evento& a, const Evento& b) {
      const auto da = paraLocal(m_fuso, a.inicio).dia;
      const auto db = paraLocal(m_fuso, b.inicio).dia;
      if (da != db) {
        return da < db;
      }
      if (a.diaInteiro != b.diaInteiro) {
        return a.diaInteiro;
      }
      return a.inicio < b.inicio;
    });
    return saida;
  }

  void Servico::criar(const Rascunho& r) {
    Rascunho semLink = r;
    semLink.origem.clear();
    m_fonte->criar(semLink, [this, origem = r.origem](const std::string& id) { m_origens.guardar(id, origem); });
  }

  void Servico::esconder(const std::string& agendaId, bool escondida) {
    if (escondida) {
      m_escondidas.insert(agendaId);
    } else {
      m_escondidas.erase(agendaId);
    }
    avisar();
  }

  void Servico::apagar(const Evento& e, Alcance alcance) {
    confirmarApagar();
    m_pendente = Pendente{e, alcance};
    m_prazo.start(kPrazoDeDesfazer, [this] { confirmarApagar(); });
    avisar();
  }

  bool Servico::desfazer() {
    if (!m_pendente) {
      return false;
    }
    m_prazo.stop();
    m_pendente.reset();
    avisar();
    return true;
  }

  void Servico::confirmarApagar() {
    if (!m_pendente) {
      return;
    }
    m_prazo.stop();
    const Pendente p = std::move(*m_pendente);
    m_pendente.reset();
    m_fonte->apagar(p.evento, p.alcance);
    avisar();
  }

} // namespace norvald::agenda
