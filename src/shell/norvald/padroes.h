#pragma once

// Norvald OS (22/12/2026): os 4 padrões do inventário de texto solto (docs/os/v4/inventario-22-12). Pedido dele:
// "as infos têm texto livre… dar uma estilizada, cards, cores foscas, dashboards". Toda tela que mostra dado usa
// estes quatro, para nada voltar a ser texto corrido:
//   ficha        cartão fosco: ícone, título, uma linha de detalhe (estados)
//   chaveValor   rótulo apagado à esquerda, valor à direita (dados técnicos)
//   medidor      barra fina com a cor pela faixa (bateria, sinal, disco)
//   aviso        faixa fosca: âmbar (atenção), vinho (erro), musgo (feito)

#include "render/core/color.h"

#include <memory>
#include <string>
#include <utility>
#include <vector>

class Flex;
class Node;

namespace norvald::padroes {

  enum class Tom { Neutro, Atencao, Erro, Feito };

  // cor do tom (fosca): âmbar #c9a24a, vinho #7a2830, musgo #5f7a5a, papel
  [[nodiscard]] Color corDoTom(Tom t, float alfa = 1.0F);
  // a cor de um medidor pela fração (0..1): < 0,2 vinho, < 0,4 âmbar, senão cobre (ou musgo, se `bomEmMusgo`)
  [[nodiscard]] Tom tomDaFracao(float fracao);

  [[nodiscard]] std::unique_ptr<Flex> ficha(const std::string& glifo, const std::string& titulo,
                                            const std::string& detalhe, float s, Tom tom = Tom::Neutro);
  // linhas de chave e valor num cartão (nível 1); cada par numa linha, valores alinhados à direita
  [[nodiscard]] std::unique_ptr<Flex> chaveValor(const std::vector<std::pair<std::string, std::string>>& linhas,
                                                 float s, float largura = 0.0F);
  // barra fina (6 px), trilho em papel 8%, preenchida na cor do tom
  [[nodiscard]] std::unique_ptr<Node> medidor(float fracao, float largura, float s, Tom tom);
  // número grande (Caslon) + rótulo + medidor embaixo: o mini-painel
  [[nodiscard]] std::unique_ptr<Flex> miniPainel(const std::string& numero, const std::string& rotulo, float fracao,
                                                 float largura, float s, Tom tom);
  [[nodiscard]] std::unique_ptr<Flex> aviso(Tom tom, const std::string& titulo, const std::string& oQueFazer, float s);

} // namespace norvald::padroes
