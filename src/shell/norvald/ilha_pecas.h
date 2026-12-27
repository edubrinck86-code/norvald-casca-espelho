#pragma once

// Norvald: as peças que toda página da ilha usa, com as medidas do protótipo aprovado em 27/12/2026
// (norvald-distro/docs/os/v4/prototipo-ilha-27-12.html). Montar sempre dentro de um relevo::Escopo.

#include "ui/controls/flex.h"

#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

class Button;
class Glyph;
class Label;

namespace norvald::ilha {

  inline constexpr float kAltura = 812.0F;    // a ilha aberta
  inline constexpr float kVao = 22.0F;        // entre colunas
  inline constexpr float kFolga = 12.0F;      // espaço para a sombra antes do corte da área que rola
  inline constexpr float kRaio = 24.0F;       // canto da coluna
  inline constexpr float kRecheio = 20.0F;    // por dentro da coluna; dos lados são 4 a mais
  inline constexpr float kGrande = 46.0F;     // o número ou nome que abre a página
  inline constexpr float kGrandeNome = 36.0F; // quando é texto, não número
  inline constexpr float kLinha = 50.0F;      // altura da tecla comprida
  inline constexpr float kCirculo = 36.0F;

  // coluna de pedra, com o recheio do protótipo
  void coluna(Flex& f, float s);
  // parte de uma coluna: só empilha, sem fundo próprio
  void bloco(Flex& f, float s);
  std::unique_ptr<Flex> vao(float altura);
  // coluna já pronta, para as páginas deles que só têm cartões empilhados
  std::unique_ptr<Flex> novaColuna(float s, Flex** out);
  // dá a cada coluna a sua parte da largura; peso 0 deixa como está
  void repartir(std::initializer_list<std::pair<Flex*, float>> colunas, float largura, float s);

  // o alto de toda coluna: nome pequeno, valor grande em Caslon e uma linha explicando
  struct Cabeca {
    Flex* topo = nullptr; // cabe uma etiqueta à direita
    Label* nome = nullptr;
    Label* grande = nullptr;
    Label* sub = nullptr;
  };
  std::unique_ptr<Flex> cabeca(Cabeca& c, std::string nome, float s, float corpo = kGrandeNome);
  void dizer(const Cabeca& c, std::string_view grande, std::string_view sub);

  // nome de seção no meio da coluna
  std::unique_ptr<Label> secao(std::string nome, float s);
  std::unique_ptr<Flex> etiqueta(std::string texto, float s, Label** out = nullptr);
  // o círculo do ícone: cavado quando desligado, de cobre quando ligado
  std::unique_ptr<Flex> circulo(std::string_view glifo, bool aceso, float s, Glyph** out = nullptr);
  void acender(Flex& circulo, Glyph* glifo, bool aceso);

  // tecla comprida: círculo, nome, detalhe e um valor à direita
  struct Linha {
    Flex* raiz = nullptr;
    Flex* circulo = nullptr;
    Glyph* glifo = nullptr;
    Label* nome = nullptr;
    Label* detalhe = nullptr;
    Label* valor = nullptr;
  };
  std::unique_ptr<Button> linha(Linha& l, std::string_view glifo, std::string nome, std::string detalhe, float s,
                                std::function<void()> aoClicar);
  // a mesma peça sem clique: o que se mexe é a chave que o chamador põe no fim dela
  std::unique_ptr<Flex> fila(Linha& l, std::string_view glifo, std::string nome, std::string detalhe, float s);

  // plaquinha com nome pequeno e valor embaixo; vão lado a lado numa fileira
  std::unique_ptr<Flex> ficha(std::string nome, float s, Label** valor);
  std::string mesPorExtenso(int mes, int ano); // "Dezembro de 2026"; mes de 0 a 11

  // o recado de uma lista vazia
  std::unique_ptr<Label> vazio(std::string texto, float s);

} // namespace norvald::ilha
