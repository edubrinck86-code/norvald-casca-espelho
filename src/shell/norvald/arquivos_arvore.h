#pragma once

// Norvald OS (21/12/2026): a árvore da lateral do Arquivos, como o painel de navegação do Windows. Pedido dele:
// "as pastas da sidebar têm que ter navegação". Só a lógica, sem tela: subpastas de um nó, se ele tem filhos (para
// mostrar a seta) e o caminho de uma raiz até a pasta aberta (para a árvore se abrir sozinha até onde a pessoa está).

#include <cstddef>
#include <filesystem>
#include <vector>

namespace norvald {

  class ArquivosArvore {
  public:
    // pasta com milhares de subpastas (node_modules): a árvore mostra as primeiras; a pasta inteira está no centro
    static constexpr std::size_t kTeto = 200;

    // subpastas diretas, por nome sem diferença de caixa; ocultas só se pedidas; erro de leitura = lista vazia
    [[nodiscard]] static std::vector<std::filesystem::path> subpastas(const std::filesystem::path& pasta,
                                                                      bool ocultas = false,
                                                                      std::size_t teto = kTeto);
    // para na primeira subpasta achada: barato para decidir se o nó ganha seta
    [[nodiscard]] static bool temSubpastas(const std::filesystem::path& pasta, bool ocultas = false);
    // pastas a abrir para `alvo` aparecer sob `raiz`: da raiz (inclusive) até o pai de `alvo`.
    // Vazio se `alvo` não está dentro de `raiz` ou é a própria raiz.
    [[nodiscard]] static std::vector<std::filesystem::path> caminhoAte(const std::filesystem::path& raiz,
                                                                       const std::filesystem::path& alvo);
  };

} // namespace norvald
