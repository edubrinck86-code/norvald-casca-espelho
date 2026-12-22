#pragma once

// Validade de uma autorização (a senha confirmada vale 2 minutos). O relógio vem de fora para dar teste.

#include <chrono>

namespace norvald {

  class CofrePrazo {
  public:
    void iniciar(std::chrono::milliseconds agora, std::chrono::milliseconds duracao) noexcept {
      m_inicio = agora;
      m_duracao = duracao;
    }
    void encerrar() noexcept { m_duracao = std::chrono::milliseconds::zero(); }
    // relógio que anda para trás também invalida
    [[nodiscard]] bool vale(std::chrono::milliseconds agora) const noexcept {
      return agora >= m_inicio && agora - m_inicio < m_duracao;
    }

  private:
    std::chrono::milliseconds m_inicio{0};
    std::chrono::milliseconds m_duracao{0};
  };

} // namespace norvald
