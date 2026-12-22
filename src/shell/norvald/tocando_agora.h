#pragma once

// 20/12/2026 (F6): o texto do "Tocando agora" (MPRIS). 21/12 (v4, U2): o cartão saiu do painel do meio e vive só na
// ilha espiada (ilha_cartoes.cpp); aqui ficam o texto e a assinatura, que os dois lados e o teste usam.

#include "dbus/mpris/mpris_service.h"

#include <optional>
#include <string>

namespace norvald {

  // Título e artista em duas linhas; faltando o título, o nome do app (identity); sem player, "Nada tocando".
  struct TextoTocando {
    std::string titulo;
    std::string detalhe;
    bool tocando = false;
    bool ha = false; // há player ativo
  };
  TextoTocando textoTocando(const std::optional<MprisPlayerInfo>& player);

  // Muda quando o cartão precisa ser refeito (faixa, estado ou player); a posição da faixa não entra,
  // porque o cartão não mostra barra de progresso.
  std::string assinaturaTocando(const std::optional<MprisPlayerInfo>& player);

} // namespace norvald
