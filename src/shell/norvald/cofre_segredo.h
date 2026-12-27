#pragma once

// Bytes de um segredo do cofre: não copia, só move, e zera a memória ao sair.

#include <cstdint>
#include <sodium.h>
#include <string_view>
#include <vector>

namespace norvald {

  class CofreSegredo {
  public:
    CofreSegredo() = default;
    ~CofreSegredo() { limpar(); }
    CofreSegredo(const CofreSegredo&) = delete;
    CofreSegredo& operator=(const CofreSegredo&) = delete;
    CofreSegredo(CofreSegredo&& o) noexcept { m_bytes.swap(o.m_bytes); }
    CofreSegredo& operator=(CofreSegredo&& o) noexcept {
      if (this != &o) {
        limpar();
        m_bytes.swap(o.m_bytes);
      }
      return *this;
    }

    // toma posse do buffer recebido, sem deixar cópia para trás
    void assumir(std::vector<std::uint8_t>& origem) noexcept {
      limpar();
      m_bytes.swap(origem);
    }
    void limpar() noexcept {
      if (!m_bytes.empty()) {
        sodium_memzero(m_bytes.data(), m_bytes.size());
      }
      m_bytes.clear();
    }
    [[nodiscard]] bool vazio() const noexcept { return m_bytes.empty(); }
    [[nodiscard]] std::string_view texto() const noexcept {
      return {reinterpret_cast<const char*>(m_bytes.data()), m_bytes.size()};
    }

  private:
    std::vector<std::uint8_t> m_bytes;
  };

} // namespace norvald
