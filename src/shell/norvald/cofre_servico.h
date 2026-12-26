#pragma once

// Fala com o org.freedesktop.secrets por D-Bus (sem libsecret). Toda chamada é bloqueante e abre a própria
// conexão: a tela chama de uma thread. Sessão "plain": o segredo passa em claro pelo barramento local da sessão.

#include "shell/norvald/cofre_dados.h"
#include "shell/norvald/cofre_segredo.h"

#include <chrono>
#include <string>
#include <vector>

namespace norvald {

  enum class CofreFalha { Nenhuma, Ausente, Cancelado, Erro };

  class CofreServico {
  public:
    explicit CofreServico(std::chrono::seconds esperaDaJanela = std::chrono::seconds(120))
        : m_espera(esperaDaJanela) {}

    // só rótulos e atributos; cofre trancado volta sem itens
    [[nodiscard]] CofreFalha listar(std::vector<CofreColecao>& saida) const;
    [[nodiscard]] CofreFalha destrancar(const std::string& colecao) const;
    [[nodiscard]] CofreFalha trancar(const std::string& colecao) const;
    [[nodiscard]] CofreFalha ler(const std::string& item, CofreSegredo& saida) const;
    [[nodiscard]] CofreFalha apagar(const std::string& item) const;

  private:
    std::chrono::seconds m_espera;
  };

} // namespace norvald
