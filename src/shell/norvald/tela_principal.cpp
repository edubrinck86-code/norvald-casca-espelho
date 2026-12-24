#include "shell/norvald/tela_principal.h"

#include <algorithm>
#include <fstream>
#include <unistd.h>
#include <utility>

namespace norvald::telas {

  namespace {
    bool nomeDeTela(const std::string& nome) {
      return !nome.empty() && nome.front() != '-' && std::ranges::all_of(nome, [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-';
      });
    }
  } // namespace

  TelaPrincipal::TelaPrincipal(std::string arquivo, std::string programa)
      : m_arquivo(std::move(arquivo)), m_programa(std::move(programa)) {}

  bool TelaPrincipal::disponivel() const { return ::access(m_programa.c_str(), X_OK) == 0; }

  std::string TelaPrincipal::escolhida() const {
    std::ifstream f(m_arquivo);
    std::string nome;
    std::getline(f, nome);
    return nomeDeTela(nome) ? nome : std::string{};
  }

  std::string TelaPrincipal::valendo(const std::vector<Monitor>& monitores, const std::string& escolhida) {
    std::string interna;
    std::string externa;
    for (const auto& m : monitores) {
      if (!m.ativo) continue;
      if (m.nome == escolhida) return m.nome;
      std::string& primeira = m.interno() ? interna : externa;
      if (primeira.empty()) primeira = m.nome;
    }
    Monitor pedida;
    pedida.nome = escolhida;
    const bool querExterna = !escolhida.empty() && !pedida.interno();
    const std::string& antes = querExterna ? externa : interna;
    return !antes.empty() ? antes : (querExterna ? interna : externa);
  }

  std::vector<std::string> TelaPrincipal::comando(const std::string& nome) const {
    if (!nomeDeTela(nome)) return {};
    return {"pkexec", m_programa, nome};
  }

} // namespace norvald::telas
