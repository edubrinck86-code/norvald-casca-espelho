#include "shell/norvald/miniaturas_fila.h"

#include <utility>

namespace norvald {

  void MiniaturasFila::pedir(const std::string& id, Aviso aviso) {
    if (m_falhou.contains(id)) return;
    if (aviso) m_avisos[id].push_back(std::move(aviso));
    if (m_rodando.contains(id)) return;
    std::erase(m_fila, id);
    m_fila.push_back(id);
  }

  std::optional<std::string> MiniaturasFila::proximo() {
    if (m_fila.empty() || m_rodando.size() >= m_porVez) return std::nullopt;
    std::string id = std::move(m_fila.back());
    m_fila.pop_back();
    m_rodando.insert(id);
    return id;
  }

  std::vector<MiniaturasFila::Aviso> MiniaturasFila::terminou(const std::string& id, bool deuCerto) {
    m_rodando.erase(id);
    std::vector<Aviso> avisos;
    if (auto no = m_avisos.extract(id); !no.empty()) avisos = std::move(no.mapped());
    if (deuCerto) return avisos;
    m_falhou.insert(id);
    return {};
  }

} // namespace norvald
