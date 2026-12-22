#include "shell/norvald/aro_espaco.h"

#include <algorithm>
#include <cctype>

namespace {

  std::string minusculas(std::string_view s) {
    std::string r(s);
    std::ranges::transform(r, r.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return r;
  }

} // namespace

namespace norvald {

  std::uint32_t corPadraoDoEspaco(std::string_view nome) {
    const std::string n = minusculas(nome);
    if (n == "tese") {
      return 0x8aa6c9;
    }
    if (n == "financeiro") {
      return 0xdca774;
    }
    if (n == "huginn") {
      return 0xc0795c;
    }
    return kCobreEspaco;
  }

  AroEspaco& AroEspaco::instancia() {
    static AroEspaco a;
    return a;
  }

  std::uint32_t AroEspaco::corDe(const std::string& nome) const {
    if (auto it = m_personalizadas.find(minusculas(nome)); it != m_personalizadas.end()) {
      return it->second;
    }
    return corPadraoDoEspaco(nome);
  }

  bool AroEspaco::semCorPropria() const {
    const std::string n = minusculas(m_nome);
    return !m_personalizadas.contains(n) && corPadraoDoEspaco(n) == kCobreEspaco;
  }

  void AroEspaco::definirCor(const std::string& nome, std::uint32_t hex) {
    const std::string chave = minusculas(nome);
    if (hex == 0) {
      m_personalizadas.erase(chave);
    } else {
      m_personalizadas[chave] = hex;
    }
    if (chave == minusculas(m_nome)) {
      m_cor = corDe(m_nome); // o aro muda na hora, sem avisar troca
    }
  }

  bool AroEspaco::trocar(const std::string& area, const std::string& nome) {
    const bool primeira = !m_iniciado;
    const bool mudouArea = area != m_area;
    m_iniciado = true;
    m_area = area;
    m_nome = nome;
    m_cor = corDe(nome);
    if (primeira || !mudouArea) {
      return false;
    }
    for (const auto& o : m_ouvintes) {
      o(m_nome, m_cor);
    }
    return true;
  }

} // namespace norvald
