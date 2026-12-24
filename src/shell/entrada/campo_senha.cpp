#include "shell/entrada/campo_senha.h"

#include <sodium.h>

namespace norvald::entrada {

  CampoSenha::CampoSenha() { (void)sodium_mlock(m_dados.data(), m_dados.size()); }

  CampoSenha::~CampoSenha() { (void)sodium_munlock(m_dados.data(), m_dados.size()); } // munlock também zera

  void CampoSenha::acrescentar(std::uint32_t c) {
    if (c < 0x20 || c == 0x7F || (c >= 0xD800 && c <= 0xDFFF) || c > 0x10FFFF) {
      return;
    }
    const std::size_t n = c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
    if (m_bytes + n > m_dados.size()) {
      return;
    }
    static constexpr std::array<unsigned, 5> kCabeca{0, 0, 0xC0, 0xE0, 0xF0};
    if (n == 1) {
      m_dados[m_bytes] = static_cast<char>(c);
    } else {
      for (std::size_t i = n - 1; i > 0; --i) {
        m_dados[m_bytes + i] = static_cast<char>(0x80 | (c & 0x3F));
        c >>= 6;
      }
      m_dados[m_bytes] = static_cast<char>(kCabeca[n] | c);
    }
    m_bytes += n;
  }

  void CampoSenha::apagar() {
    while (m_bytes > 0) {
      const auto u = static_cast<unsigned char>(m_dados[--m_bytes]);
      m_dados[m_bytes] = 0;
      if ((u & 0xC0) != 0x80) {
        break;
      }
    }
  }

  void CampoSenha::limpar() noexcept {
    sodium_memzero(m_dados.data(), m_dados.size());
    m_bytes = 0;
  }

  std::size_t CampoSenha::caracteres() const noexcept {
    std::size_t n = 0;
    for (std::size_t i = 0; i < m_bytes; ++i) {
      n += (static_cast<unsigned char>(m_dados[i]) & 0xC0) != 0x80 ? 1U : 0U;
    }
    return n;
  }

} // namespace norvald::entrada
