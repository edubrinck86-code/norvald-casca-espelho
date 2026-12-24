#pragma once

// Desenha a árvore do nv-md com os controles da casca. Só tokens do norvald_estilo, claro e escuro.

#include "shell/norvald/markdown_trechos.h"
#include "ui/palette.h"

#include <nv_md.hpp>

#include <filesystem>
#include <functional>
#include <memory>
#include <string>

class Flex;
class Label;
class Renderer;

namespace norvald {

  class MarkdownDesenho {
  public:
    // pasta = onde procurar as imagens locais; escala = a da janela; aoCarregar = refazer o layout quando uma
    // imagem, decodificada em segundo plano, chegar
    MarkdownDesenho(Renderer& renderer, float escala, std::filesystem::path pasta, std::function<void()> aoCarregar);

    [[nodiscard]] std::unique_ptr<Flex> desenhar(const nv::md::Document& doc, float largura);
    // documento grande demais: parou de desenhar antes do fim
    [[nodiscard]] bool cortado() const noexcept { return m_cortado; }

  private:
    static constexpr int kMaxPecas = 400; // cada texto vira textura: o teto segura a abertura
    static constexpr int kMaxImagens = 6;

    void bloco(Flex& pai, const nv::md::Block& b, float largura);
    void filhos(Flex& pai, const nv::md::Block& b, float largura, float vao);
    void titulo(Flex& pai, const nv::md::Block& b, float largura);
    void lista(Flex& pai, const nv::md::Block& b, float largura);
    void citacao(Flex& pai, const nv::md::Block& b, float largura);
    void aviso(Flex& pai, const nv::md::Block& b, float largura);
    void codigo(Flex& pai, const std::string& texto, float largura);
    void tabela(Flex& pai, const nv::md::Block& b, float largura);
    void imagem(Flex& pai, const nv::md::Block& b, float largura);
    std::unique_ptr<Label> texto(const std::string& marcacao, float tamanho, const ColorSpec& cor, float largura);
    [[nodiscard]] bool cabe();

    Renderer& m_renderer;
    float m_s;
    std::filesystem::path m_pasta;
    std::function<void()> m_aoCarregar;
    MarkdownTrechos m_trechos;
    int m_pecas = 0;
    int m_imagens = 0;
    bool m_cortado = false;
  };

} // namespace norvald
