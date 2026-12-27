#pragma once

// Norvald OS (22/12/2026), pedido dele: "definir a tela principal e o OS identificar isso no clique de ligar". A escolha
// fica em /etc/norvald/tela-principal, porque vale antes de alguém entrar: abertura, login e desligar aparecem só nela.
// Quem apaga e acende as telas é o norvald-uma-tela (norvald-distro/os/partida); a regra de `valendo` é a mesma dele.

#include "shell/norvald/monitores.h"

#include <string>
#include <vector>

namespace norvald::telas {

  class TelaPrincipal {
  public:
    static constexpr const char* kArquivo = "/etc/norvald/tela-principal";
    static constexpr const char* kPrograma = "/usr/local/sbin/norvald-tela-principal";

    explicit TelaPrincipal(std::string arquivo = kArquivo, std::string programa = kPrograma);

    [[nodiscard]] bool disponivel() const; // sem o programa não há quem leve a escolha para a partida
    [[nodiscard]] std::string escolhida() const; // "" = nenhuma escolha
    // a que assume com os monitores ligados agora; "" se não há nenhum. A escolhida pode estar desligada ou noutra porta.
    [[nodiscard]] static std::string valendo(const std::vector<Monitor>& monitores, const std::string& escolhida);
    // vazio se o nome não serve
    [[nodiscard]] std::vector<std::string> comando(const std::string& nome) const;

  private:
    std::string m_arquivo;
    std::string m_programa;
  };

} // namespace norvald::telas
