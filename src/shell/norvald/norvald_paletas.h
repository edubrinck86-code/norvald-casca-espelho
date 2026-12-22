#pragma once

// Norvald OS (13/12/2026): os estados dos botões e cartões do protótipo aprovado, num lugar só.
// Painel rápido e Configurações tiram daqui, para um ajuste valer nas duas telas.

#include "ui/controls/button.h"

class Flex;

namespace norvald::paletas {

  // cartão com borda (.rp-desl, .rp-tog, .rp-linha): fundo .05, borda --linha, hover .08
  Button::ButtonPalette cartao();
  // ícone solto (.rp-pe .ib): sem fundo; hover .10 e tinta clara
  Button::ButtonPalette icone();
  // .btn (contorno --linha-forte) e .btn.pri (destaque cheio, tinta escura)
  Button::ButtonPalette botao(bool principal);
  // item da lateral das Configurações (.cn): pílula; hover .07; escolhido com destaque a .18 e tinta clara
  Button::ButtonPalette navegacao();

  // .cartao das Configurações: só a borda --linha, raio 13, folga 11/12
  void cartaoAjustes(Flex& cartao, float escala);

} // namespace norvald::paletas
