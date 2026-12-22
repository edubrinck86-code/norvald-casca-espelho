#pragma once

// Norvald OS (21/12/2026): os Favoritos da lateral do Arquivos, agora da pessoa. Pedido dele: "poder reordenar as
// pastas, por enquanto tá tudo travado". Fixar, desafixar e mudar de lugar (arrastando ou pelo menu); a lista fica
// em ~/.config/norvald/arquivos-favoritos.json. Sem arquivo, nasce com Início, Documentos, Downloads e Imagens.

#include <cstddef>
#include <filesystem>
#include <optional>
#include <vector>

namespace norvald {

  class ArquivosFavoritos {
  public:
    // `arquivo` vazio = só em memória (testes)
    explicit ArquivosFavoritos(std::filesystem::path arquivo = {});

    [[nodiscard]] static std::filesystem::path arquivoPadrao();

    // lê do disco; sem arquivo ou com arquivo estragado, usa `padrao`
    void carregar(const std::vector<std::filesystem::path>& padrao);
    [[nodiscard]] const std::vector<std::filesystem::path>& pastas() const noexcept { return m_pastas; }
    [[nodiscard]] bool contem(const std::filesystem::path& pasta) const;
    [[nodiscard]] std::optional<std::size_t> posicao(const std::filesystem::path& pasta) const;

    // false se já estava (nada muda). `antesDe` fora da lista = no fim.
    bool fixar(const std::filesystem::path& pasta, std::size_t antesDe = static_cast<std::size_t>(-1));
    bool desafixar(const std::filesystem::path& pasta);
    // tira de `de` e põe na posição `para` da lista final (como o arrastar mostra); false se nada mudou
    bool mover(std::size_t de, std::size_t para);

  private:
    void salvar() const;

    std::filesystem::path m_arquivo;
    std::vector<std::filesystem::path> m_pastas;
  };

} // namespace norvald
