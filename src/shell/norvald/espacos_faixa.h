#pragma once

// 22/12/2026 (ele: "os workspaces ocupam muito espaço… só o workspace e nome", "estilizada"; desenho aprovado por
// imagem): a linha dos espaços no painel da ilha. Número em romano e nome em Caslon, a letra da hora; um fio atravessa
// a faixa e o losango, na cor do espaço, marca o aberto e corre até o escolhido.

#include "compositors/workspace_backend.h"

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class AnimationManager;
class Box;
class Flex;
class Node;

namespace norvald::faixa {

  inline constexpr std::size_t kPorLinha = 7;

  // Altura do conteúdo (sem escala); o "+" conta como um espaço. Até duas linhas à vista, o resto rola.
  float altura(std::size_t espacos);
  // I, II, III…: o número do espaço, o mesmo do atalho; fora de 1–39, vazio
  std::string romano(int numero);

  class Espacos {
  public:
    std::unique_ptr<Flex> montar(const std::vector<Workspace>& espacos, float escala,
                                 std::function<void(const std::string& id)> abrir, std::function<void()> novo);
    // depois do layout: a marca vai para debaixo do espaço aberto
    void posicionar();
    void correr(AnimationManager& animacoes, const std::string& id, std::function<void()> aoChegar);
    void soltar(); // os nós morreram com o painel

  private:
    struct Item {
      std::string id;
      Node* no = nullptr;
      Node* linha = nullptr;
    };
    void marcarEm(float x, float y, float largura);

    std::vector<Item> m_itens;
    std::vector<std::pair<Node*, Box*>> m_fios; // linha e o fio que a atravessa
    std::size_t m_aberto = 0;
    Flex* m_raiz = nullptr;
    Box* m_esquerda = nullptr;
    Box* m_direita = nullptr;
    Box* m_losango = nullptr;
    float m_escala = 1.0F;
    bool m_correndo = false;
  };

} // namespace norvald::faixa
