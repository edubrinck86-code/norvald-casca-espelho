#include "shell/norvald/tarefas_origens.h"

#include <fstream>
#include <nlohmann/json.hpp>
#include <system_error>

namespace norvald::tarefas {

  bool ehOrigem(std::string_view link) { return link.size() > 10 && link.starts_with("norvald://"); }

  void Origens::abrir(std::filesystem::path arquivo) {
    m_arquivo = std::move(arquivo);
    m_links.clear();
    std::ifstream in(m_arquivo);
    if (!in) return;
    const auto j = nlohmann::json::parse(in, nullptr, false);
    if (!j.is_object()) {
      // arquivo estragado: guarda de lado em vez de escrever por cima
      std::error_code ec;
      std::filesystem::rename(m_arquivo, m_arquivo.string() + ".ilegivel", ec);
      return;
    }
    for (const auto& [id, link] : j.items()) {
      if (link.is_string()) m_links[id] = link.get<std::string>();
    }
  }

  std::string Origens::de(const std::string& id) const {
    const auto it = m_links.find(id);
    return it == m_links.end() ? std::string{} : it->second;
  }

  void Origens::definir(const std::string& id, const std::string& link) {
    if (id.empty()) return;
    if (link.empty()) {
      if (m_links.erase(id) == 0) return;
    } else {
      if (!ehOrigem(link)) return;
      m_links[id] = link;
    }
    salvar();
  }

  void Origens::trocarId(const std::string& antigo, const std::string& novo) {
    const auto it = m_links.find(antigo);
    if (it == m_links.end() || novo.empty() || novo == antigo) return;
    m_links[novo] = it->second;
    m_links.erase(antigo);
    salvar();
  }

  void Origens::salvar() const {
    if (m_arquivo.empty()) return;
    std::error_code ec;
    std::filesystem::create_directories(m_arquivo.parent_path(), ec);
    const std::filesystem::path novo = m_arquivo.string() + ".novo";
    {
      std::ofstream out(novo, std::ios::trunc);
      // o nome de um arquivo pode não ser UTF-8 válido: troca em vez de lançar exceção
      out << nlohmann::json(m_links).dump(2, ' ', false, nlohmann::json::error_handler_t::replace);
      if (!out.flush()) return; // disco cheio: fica o arquivo de antes
    }
    std::filesystem::rename(novo, m_arquivo, ec);
  }

} // namespace norvald::tarefas
