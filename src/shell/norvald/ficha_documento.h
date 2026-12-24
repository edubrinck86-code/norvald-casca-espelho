#pragma once

// Norvald OS (14/12/2026): a .ficha do protótipo v2. Documento é uma folha de vidro escuro com o canto dobrado,
// linhas de texto e a luz do tipo acesa por baixo (pdf cobre, planilha verde, markdown verde-água, texto azul).
// Pasta é a mesma folha com a pasta acesa em musgo. Usada no Arquivos e, menor, na prateleira.

#include <filesystem>
#include <functional>
#include <memory>

class Node;
class Renderer;

namespace norvald {

  // largura 54 × altura 66 no protótipo, vezes `tamanho` (1 = grade do Arquivos, 0.8 = prateleira)
  std::unique_ptr<Node> fichaDocumento(const std::filesystem::path& arquivo, bool pasta, float escala,
                                       float tamanho = 1.0F, bool selecionada = false);

  // 22/12: a mesma ficha, mas com a 1ª página do PDF (ou a própria imagem) quando já existe miniatura. Se ainda não
  // existe, pede em segundo plano, devolve a ficha do tipo e chama `aoFicar` quando a miniatura ficar pronta.
  std::unique_ptr<Node> fichaComMiniatura(const std::filesystem::path& arquivo, bool pasta, float escala,
                                          float tamanho, bool selecionada, Renderer& renderer,
                                          std::function<void()> aoFicar, int lado = 512);

} // namespace norvald
