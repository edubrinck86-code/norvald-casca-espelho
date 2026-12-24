#pragma once

// 22/12/2026 (ele: "não tem como selecionar vários com clique e arrasto do mouse, também segurando cmd"):
// a seleção do Arquivos. Comporta-se como o índice único que era antes (foco), mais o conjunto marcado.

#include <cstddef>
#include <set>

namespace norvald {

  class ArquivosSelecao {
  public:
    // ler e atribuir como o índice de antes: atribuir deixa só aquele item (ou nada, com -1)
    operator int() const noexcept { return m_foco; } // NOLINT(google-explicit-constructor)
    ArquivosSelecao& operator=(int indice);

    [[nodiscard]] int foco() const noexcept { return m_foco; }
    [[nodiscard]] bool contem(int indice) const { return m_marcados.contains(indice); }
    [[nodiscard]] std::size_t quantos() const noexcept { return m_marcados.size(); }
    [[nodiscard]] bool varios() const noexcept { return m_marcados.size() > 1; }
    [[nodiscard]] const std::set<int>& marcados() const noexcept { return m_marcados; }

    void alternar(int indice);          // Cmd+clique
    void ate(int indice);               // Shift+clique: da âncora até aqui
    void tudo(int total);               // Cmd+A
    void marcar(std::set<int> indices); // laço: o conjunto pronto
    void caber(int total);              // a lista encolheu

    // laço com Cmd ou Shift: inverte o que ele tocou em relação ao que já estava marcado
    [[nodiscard]] static std::set<int> inverter(const std::set<int>& base, const std::set<int>& tocados);

  private:
    int m_foco = -1;
    int m_ancora = -1;
    std::set<int> m_marcados;
  };

} // namespace norvald
