#pragma once

// O que se digita na entrada: buffer fixo, fora do swap e zerado. Não usa o Input, que guarda std::string.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace norvald::entrada {

  class CampoSenha {
  public:
    static constexpr std::size_t kCapacidade = 512;

    CampoSenha();
    ~CampoSenha();
    CampoSenha(const CampoSenha&) = delete;
    CampoSenha& operator=(const CampoSenha&) = delete;

    void acrescentar(std::uint32_t codigo); // um caractere Unicode; controle é ignorado
    void apagar();                          // o último caractere inteiro
    void limpar() noexcept;
    [[nodiscard]] bool vazio() const noexcept { return m_bytes == 0; }
    [[nodiscard]] std::size_t caracteres() const noexcept;
    [[nodiscard]] std::string_view texto() const noexcept { return {m_dados.data(), m_bytes}; }

  private:
    std::array<char, kCapacidade> m_dados{};
    std::size_t m_bytes = 0;
  };

} // namespace norvald::entrada
