#pragma once

// 22/12/2026 (ele: "quando clico em adicionar, ele abre uma tela antiga do gnome"): o pedido de um app para a
// pessoa escolher arquivos. Quem atende é a própria janela do Arquivos, com uma barra embaixo.

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace norvald {

  struct FiltroEscolha {
    std::string nome;
    std::vector<std::string> globs; // "*.pdf"
    std::vector<std::string> mimes; // "application/pdf", "image/*"

    // sem regra nenhuma aceita tudo; maiúscula não importa (FOTO.JPG passa em *.jpg)
    [[nodiscard]] bool aceita(const std::filesystem::path& arquivo) const;
  };

  struct PedidoEscolha {
    enum class Tipo : std::uint8_t { Abrir, Pasta, Salvar, SalvarVarios };
    Tipo tipo = Tipo::Abrir;
    bool varios = false;
    std::string titulo;
    std::string botao;                 // "Adicionar"; vazio usa o verbo do tipo
    std::string janelaMae;             // "wayland:<handle>" de quem pediu
    std::filesystem::path pasta;       // onde começar; vazio = a última usada
    std::string nome;                  // Salvar: nome sugerido
    std::vector<std::string> nomes;    // SalvarVarios: os nomes que o app vai gravar na pasta escolhida
    std::vector<FiltroEscolha> filtros;
    int filtro = -1;

    [[nodiscard]] bool escolhePasta() const noexcept { return tipo == Tipo::Pasta || tipo == Tipo::SalvarVarios; }
    [[nodiscard]] std::string verbo() const;
  };

  struct RespostaEscolha {
    bool ok = false;
    std::vector<std::filesystem::path> caminhos;
    int filtro = -1;
  };

  // file:// com cada pedaço do caminho codificado (espaço, acento, #, %)
  [[nodiscard]] std::string uriDoArquivo(const std::filesystem::path& caminho);

} // namespace norvald
