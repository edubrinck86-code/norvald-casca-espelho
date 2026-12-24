#pragma once

// Norvald OS (18/12/2026): tamanhos da tela Armazenamento. Mede o que o disco gasta de verdade (blocos alocados,
// como o du), não o tamanho aparente: arquivo esparso e pasta cheia de coisa pequena enganam o segundo.

#include <cstdint>
#include <string>

namespace norvald {

  struct UsoDoDisco {
    std::uint64_t total = 0;
    std::uint64_t livre = 0; // o que um usuário comum ainda pode gravar (f_bavail)
    [[nodiscard]] std::uint64_t usado() const { return total > livre ? total - livre : 0; }
    [[nodiscard]] double fracaoUsada() const { return total == 0 ? 0.0 : static_cast<double>(usado()) / static_cast<double>(total); }
  };

  class ArmazenamentoMedidor {
  public:
    // bytes alocados sob `caminho` (arquivo ou pasta). Não segue link simbólico; o que não dá para ler é pulado.
    // Pode demorar numa pasta grande: chamar fora da thread da tela.
    [[nodiscard]] static std::uint64_t tamanho(const std::string& caminho);

    // statvfs do ponto; total 0 se falhar
    [[nodiscard]] static UsoDoDisco usoDoDisco(const std::string& caminho);

    // "1,4 GB", "820 MB", "12 KB", "0 B": decimal (GB = 10^9, como o disco vem na caixa) e vírgula
    [[nodiscard]] static std::string formatar(std::uint64_t bytes);
  };

} // namespace norvald
