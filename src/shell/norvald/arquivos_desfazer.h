#pragma once

// 22/12/2026: Cmd+Z do Arquivos. Com seleção de vários, um arrasto errado leva muita coisa de uma vez.
// Guarda o que mover, renomear e mandar para a lixeira fizeram; desfazer nunca sobrescreve.

#include "shell/norvald/arquivos_lixeira.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace norvald {

  class ArquivosDesfazer {
  public:
    struct Passo {
      enum class Tipo : std::uint8_t { Mover, Renomear, Lixeira };
      Tipo tipo = Tipo::Mover;
      std::filesystem::path antes;
      std::filesystem::path agora; // Mover e Renomear
      std::string noLixo;          // Lixeira: nome dentro de files/
    };
    struct Resultado {
      bool havia = false; // false: não tinha nada para desfazer
      std::vector<std::filesystem::path> voltaram;
      std::string erro;   // do último que não voltou
    };

    void registrar(std::vector<Passo> passos); // uma ação da pessoa = um desfazer
    [[nodiscard]] bool ha() const noexcept { return !m_acoes.empty(); }
    Resultado desfazer(const ArquivosLixeira& lixeira);

  private:
    static constexpr std::size_t kTeto = 50;
    std::vector<std::vector<Passo>> m_acoes;
  };

} // namespace norvald
