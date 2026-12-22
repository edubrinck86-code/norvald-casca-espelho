#include "shell/norvald/arquivos_selecao.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace norvald {

  ArquivosSelecao& ArquivosSelecao::operator=(int indice) {
    m_foco = m_ancora = std::max(-1, indice);
    m_marcados.clear();
    if (m_foco >= 0) m_marcados.insert(m_foco);
    return *this;
  }

  void ArquivosSelecao::alternar(int indice) {
    if (indice < 0) return;
    if (m_marcados.erase(indice) > 0) {
      m_foco = m_marcados.empty() ? -1 : *m_marcados.rbegin();
    } else {
      m_marcados.insert(indice);
      m_foco = indice;
    }
    m_ancora = m_foco;
  }

  void ArquivosSelecao::ate(int indice) {
    if (indice < 0) return;
    if (m_ancora < 0) m_ancora = indice;
    m_marcados.clear();
    for (int i = std::min(m_ancora, indice); i <= std::max(m_ancora, indice); ++i) m_marcados.insert(i);
    m_foco = indice;
  }

  void ArquivosSelecao::tudo(int total) {
    m_marcados.clear();
    for (int i = 0; i < total; ++i) m_marcados.insert(i);
    if (total <= 0) {
      m_foco = m_ancora = -1;
    } else if (m_foco < 0 || m_foco >= total) {
      m_foco = m_ancora = 0;
    }
  }

  void ArquivosSelecao::marcar(std::set<int> indices) {
    m_marcados = std::move(indices);
    if (!m_marcados.contains(m_foco)) m_foco = m_marcados.empty() ? -1 : *m_marcados.begin();
    m_ancora = m_foco;
  }

  void ArquivosSelecao::caber(int total) {
    std::erase_if(m_marcados, [total](int i) { return i >= total; });
    if (m_foco >= total) m_foco = m_marcados.empty() ? -1 : *m_marcados.rbegin();
    if (m_ancora >= total) m_ancora = m_foco;
  }

  std::set<int> ArquivosSelecao::inverter(const std::set<int>& base, const std::set<int>& tocados) {
    std::set<int> r;
    std::ranges::set_symmetric_difference(base, tocados, std::inserter(r, r.end()));
    return r;
  }

} // namespace norvald
