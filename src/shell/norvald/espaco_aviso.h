#pragma once

// Norvald OS (21/12/2026, v4): o nome do espaço sob a ilha ao trocar, ~1,3 s. Só o relógio do aviso; quem desenha
// consulta opacidade() e pede redesenho enquanto visivel() (parado, nada se redesenha).

#include <cstdint>
#include <string>

namespace norvald {

  class EspacoAviso {
  public:
    static constexpr std::int64_t kDuracaoMs = 1300;
    static constexpr std::int64_t kEntradaMs = 240; // ease-out forte
    static constexpr std::int64_t kSaidaMs = 200;

    void mostrar(std::string nome, std::uint32_t cor, std::int64_t agoraMs);
    [[nodiscard]] bool visivel(std::int64_t agoraMs) const;
    [[nodiscard]] float opacidade(std::int64_t agoraMs) const; // 0..1
    [[nodiscard]] const std::string& nome() const { return m_nome; }
    [[nodiscard]] std::uint32_t cor() const { return m_cor; }

  private:
    std::string m_nome;
    std::uint32_t m_cor = 0;
    std::int64_t m_inicio = -1;
  };

} // namespace norvald
