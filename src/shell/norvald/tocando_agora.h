#pragma once

// 20/12/2026 (F6): o texto do "Tocando agora" (MPRIS). 21/12 (v4, U2): o cartão saiu do painel do meio e vive só na
// ilha espiada (ilha_cartoes.cpp); aqui ficam o texto e a assinatura, que os dois lados e o teste usam.

#include "dbus/mpris/mpris_service.h"

#include <cstdint>
#include <optional>
#include <string>

namespace norvald {

  // Título e artista em duas linhas; faltando o título, o nome do app (identity); sem player, "Nada tocando".
  struct TextoTocando {
    std::string titulo;
    std::string detalhe;
    std::string album;
    bool tocando = false;
    bool ha = false; // há player ativo
  };
  TextoTocando textoTocando(const std::optional<MprisPlayerInfo>& player);

  // A barra do Tocando (22/12, ele): só mostra, não controla. Sem duração (rádio, ao vivo), não há barra.
  struct TempoDaFaixa {
    std::string passado;
    std::string total;
    float fracao = 0.0F;
    bool ha = false;
  };
  TempoDaFaixa tempoDaFaixa(std::int64_t posicaoUs, std::int64_t duracaoUs);

  // Muda quando o cartão precisa ser refeito (faixa, capa, estado, repetição ou player); a posição da faixa não entra:
  // a barra anda sozinha no lugar, sem refazer o cartão.
  std::string assinaturaTocando(const std::optional<MprisPlayerInfo>& player);

} // namespace norvald
