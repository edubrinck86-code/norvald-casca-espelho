#include "shell/norvald/arquivos_favoritos.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <system_error>

namespace fs = std::filesystem;

namespace norvald {

  namespace {
    fs::path limpo(const fs::path& p) {
      fs::path r = p.lexically_normal();
      if (r.has_relative_path() && r.filename().empty()) r = r.parent_path();
      return r;
    }
  } // namespace

  ArquivosFavoritos::ArquivosFavoritos(fs::path arquivo) : m_arquivo(std::move(arquivo)) {}

  fs::path ArquivosFavoritos::arquivoPadrao() {
    if (const char* x = std::getenv("XDG_CONFIG_HOME"); x != nullptr && *x != '\0') {
      return fs::path(x) / "norvald/arquivos-favoritos.json";
    }
    const char* h = std::getenv("HOME");
    return fs::path(h != nullptr ? h : "/") / ".config/norvald/arquivos-favoritos.json";
  }

  void ArquivosFavoritos::carregar(const std::vector<fs::path>& padrao) {
    m_pastas.clear();
    if (!m_arquivo.empty()) {
      std::ifstream in(m_arquivo);
      if (in) {
        const auto j = nlohmann::json::parse(in, nullptr, false);
        if (j.is_object() && j.contains("pastas") && j["pastas"].is_array()) {
          for (const auto& p : j["pastas"]) {
            if (p.is_string() && !p.get<std::string>().empty() && !contem(p.get<std::string>())) {
              m_pastas.push_back(limpo(p.get<std::string>()));
            }
          }
          return; // lista vazia salva de propósito continua vazia
        }
      }
    }
    for (const auto& p : padrao) {
      if (!contem(p)) m_pastas.push_back(limpo(p));
    }
  }

  bool ArquivosFavoritos::contem(const fs::path& pasta) const { return posicao(pasta).has_value(); }

  std::optional<std::size_t> ArquivosFavoritos::posicao(const fs::path& pasta) const {
    const auto alvo = limpo(pasta);
    const auto it = std::ranges::find(m_pastas, alvo);
    if (it == m_pastas.end()) return std::nullopt;
    return static_cast<std::size_t>(it - m_pastas.begin());
  }

  bool ArquivosFavoritos::fixar(const fs::path& pasta, std::size_t antesDe) {
    if (pasta.empty() || contem(pasta)) return false;
    const auto onde = std::min(antesDe, m_pastas.size());
    m_pastas.insert(m_pastas.begin() + static_cast<std::ptrdiff_t>(onde), limpo(pasta));
    salvar();
    return true;
  }

  bool ArquivosFavoritos::desafixar(const fs::path& pasta) {
    const auto i = posicao(pasta);
    if (!i) return false;
    m_pastas.erase(m_pastas.begin() + static_cast<std::ptrdiff_t>(*i));
    salvar();
    return true;
  }

  bool ArquivosFavoritos::mover(std::size_t de, std::size_t para) {
    if (de >= m_pastas.size()) return false;
    para = std::min(para, m_pastas.size() - 1);
    if (de == para) return false;
    auto p = m_pastas[de];
    m_pastas.erase(m_pastas.begin() + static_cast<std::ptrdiff_t>(de));
    m_pastas.insert(m_pastas.begin() + static_cast<std::ptrdiff_t>(para), std::move(p));
    salvar();
    return true;
  }

  void ArquivosFavoritos::salvar() const {
    if (m_arquivo.empty()) return;
    std::error_code ec;
    fs::create_directories(m_arquivo.parent_path(), ec);
    nlohmann::json j;
    j["pastas"] = nlohmann::json::array();
    for (const auto& p : m_pastas) j["pastas"].push_back(p.string());
    // grava ao lado e troca: desligar no meio não deixa o arquivo pela metade
    const auto tmp = m_arquivo.string() + ".novo";
    {
      std::ofstream out(tmp, std::ios::trunc);
      if (!out) return;
      out << j.dump(2) << '\n';
    }
    fs::rename(tmp, m_arquivo, ec);
  }

} // namespace norvald
