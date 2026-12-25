#include "shell/norvald/espacos_nomes.h"

#include <nlohmann/json.hpp>

#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace {

  fs::path arquivo() {
    const char* estado = std::getenv("XDG_STATE_HOME");
    const char* casa = std::getenv("HOME");
    fs::path base = (estado != nullptr && *estado != '\0') ? fs::path(estado)
                                                            : fs::path(casa != nullptr ? casa : "/tmp") / ".local/state";
    return base / "noctalia" / "espacos.json";
  }

} // namespace

namespace norvald {

  EspacosNomes& EspacosNomes::instancia() {
    static EspacosNomes e;
    return e;
  }

  EspacosNomes::EspacosNomes() { ler(); }

  std::optional<PastaDoEspaco> EspacosNomes::de(const std::string& area) const {
    if (auto it = m_areas.find(area); it != m_areas.end()) {
      return it->second;
    }
    return std::nullopt;
  }

  void EspacosNomes::dar(const std::string& area, PastaDoEspaco p) {
    m_areas[area] = std::move(p);
    gravar();
  }

  void EspacosNomes::soltar(const std::string& area) {
    if (m_areas.erase(area) > 0) {
      gravar();
    }
  }

  void EspacosNomes::ler() {
    std::ifstream in(arquivo());
    if (!in) {
      return;
    }
    const auto j = nlohmann::json::parse(in, nullptr, false);
    if (!j.is_object()) {
      return;
    }
    for (const auto& [area, v] : j.items()) {
      if (v.is_object()) {
        m_areas[area] = {v.value("nome", ""), v.value("pasta", "")};
      }
    }
  }

  void EspacosNomes::gravar() const {
    nlohmann::json j = nlohmann::json::object();
    for (const auto& [area, p] : m_areas) {
      j[area] = {{"nome", p.nome}, {"pasta", p.pasta}};
    }
    const fs::path destino = arquivo();
    std::error_code erro;
    fs::create_directories(destino.parent_path(), erro);
    // grava ao lado e troca, para um desligamento no meio não deixar o arquivo pela metade
    const fs::path temp = destino.string() + ".novo";
    {
      std::ofstream out(temp, std::ios::trunc);
      out << j.dump(2);
    }
    fs::rename(temp, destino, erro);
  }

} // namespace norvald
