#include "shell/norvald/tocando_agora.h"

#include "time/time_format.h"

#include <algorithm>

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
  t.album = player->album != player->title ? player->album : std::string{}; // single: o disco tem o nome da faixa
  return t;
}

norvald::TempoDaFaixa norvald::tempoDaFaixa(std::int64_t posicaoUs, std::int64_t duracaoUs) {
  constexpr std::int64_t kSegundo = 1000000;
  constexpr std::int64_t kDia = 24 * 3600 * kSegundo; // transmissão ao vivo costuma vir com duração absurda
  if (duracaoUs < kSegundo || duracaoUs >= kDia) {
    return {};
  }
  const std::int64_t pos = std::clamp<std::int64_t>(posicaoUs, 0, duracaoUs);
  return {.passado = formatClockTime(pos / kSegundo), .total = formatClockTime(duracaoUs / kSegundo),
          .fracao = static_cast<float>(static_cast<double>(pos) / static_cast<double>(duracaoUs)), .ha = true};
}

std::string norvald::assinaturaTocando(const std::optional<MprisPlayerInfo>& player) {
  if (!player.has_value()) {
    return {};
  }
  return player->busName + "|" + player->playbackStatus + "|" + player->title + "|" + joinedArtists(player->artists)
      + "|" + player->album + "|" + player->artUrl + "|" + player->loopStatus + (player->canGoNext ? "|>" : "|")
      + (player->canGoPrevious ? "<" : "") + "|" + tempoDaFaixa(0, player->lengthUs).total;
}
