#include "shell/norvald/tocando_agora.h"

norvald::TextoTocando norvald::textoTocando(const std::optional<MprisPlayerInfo>& player) {
  TextoTocando t;
  if (!player.has_value()) {
    t.titulo = "Nada tocando";
    return t;
  }
  t.ha = true;
  t.tocando = player->playbackStatus == "Playing";
  t.titulo = !player->title.empty() ? player->title : (!player->identity.empty() ? player->identity : "Sem título");
  t.detalhe = joinedArtists(player->artists);
  if (t.detalhe.empty()) {
    t.detalhe = player->identity;
  }
  return t;
}

std::string norvald::assinaturaTocando(const std::optional<MprisPlayerInfo>& player) {
  if (!player.has_value()) {
    return {};
  }
  return player->busName + "|" + player->playbackStatus + "|" + player->title + "|" + joinedArtists(player->artists);
}
