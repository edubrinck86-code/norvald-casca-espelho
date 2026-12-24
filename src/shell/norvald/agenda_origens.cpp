#include "shell/norvald/agenda_origens.h"

#include <nlohmann/json.hpp>

namespace norvald::agenda {

  void Origens::carregar(const std::string& json) {
    m_porId.clear();
    const auto j = nlohmann::json::parse(json, nullptr, false);
    if (!j.is_object()) {
      return;
    }
    for (const auto& [id, link] : j.items()) {
      if (link.is_string() && valida(link.get<std::string>())) {
        m_porId[id] = link.get<std::string>();
      }
    }
  }

  const std::string* Origens::de(const std::string& eventoId) const {
    const auto it = m_porId.find(eventoId);
    return it == m_porId.end() ? nullptr : &it->second;
  }

  void Origens::guardar(const std::string& eventoId, const std::string& link) {
    if (eventoId.empty() || !valida(link)) {
      return;
    }
    m_porId[eventoId] = link;
    if (m_gravar) {
      m_gravar(serializar());
    }
  }

  std::string Origens::serializar() const { return nlohmann::json(m_porId).dump(); }

} // namespace norvald::agenda
