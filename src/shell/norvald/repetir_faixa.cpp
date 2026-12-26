#include "shell/norvald/repetir_faixa.h"

#include "dbus/mpris/mpris_service.h"
#include "shell/norvald/musica_site.h"

#include <algorithm>

namespace {
  constexpr std::int64_t kFimMs = 900;          // o que falta quando se volta ao começo: depois disso o site troca de faixa
  constexpr std::int64_t kMaiorEsperaMs = 4000; // o dono pode arrastar a faixa nesse meio-tempo
} // namespace

norvald::Repeticao norvald::repeticaoDe(const MprisPlayerInfo& player, bool pelaCasca) {
  if (!player.temLoop) {
    return pelaCasca ? Repeticao::Faixa : Repeticao::Nao;
  }
  return player.loopStatus == "Track" ? Repeticao::Faixa
      : player.loopStatus == "Playlist" ? Repeticao::Lista
                                        : Repeticao::Nao;
}

std::optional<norvald::Repeticao> norvald::proximaRepeticao(const MprisPlayerInfo& player, bool pelaCasca) {
  const Repeticao agora = repeticaoDe(player, pelaCasca);
  if (player.temLoop) {
    return agora == Repeticao::Nao ? Repeticao::Lista : agora == Repeticao::Lista ? Repeticao::Faixa : Repeticao::Nao;
  }
  if (!player.canSeek || player.lengthUs <= 0) {
    return std::nullopt;
  }
  return agora == Repeticao::Faixa ? Repeticao::Nao : Repeticao::Faixa;
}

std::optional<std::int64_t> norvald::esperaParaRepetir(std::int64_t posicaoUs, std::int64_t duracaoUs, double ritmo) {
  if (duracaoUs <= 3 * kFimMs * 1000) {
    return std::nullopt; // sem duração (ao vivo) ou só um toque
  }
  const double faltaMs = static_cast<double>(duracaoUs - posicaoUs) / 1000.0 / std::max(0.1, ritmo);
  const auto espera = static_cast<std::int64_t>(faltaMs) - kFimMs;
  return std::clamp<std::int64_t>(espera, 0, kMaiorEsperaMs);
}

norvald::RepetirFaixa& norvald::RepetirFaixa::instancia() {
  static RepetirFaixa unico;
  return unico;
}

void norvald::RepetirFaixa::alternar(MprisService& mpris) {
  const auto player = mpris.activePlayer();
  if (!player.has_value()) {
    return;
  }
  // o site que está tocando faz ele mesmo; o relógio daqui é só para quem não oferece nada
  if (MusicaSite::instancia().vale(*player)) {
    m_player.clear();
    m_relogio.stop();
    MusicaSite::instancia().alternar();
    return;
  }
  const auto proxima = proximaRepeticao(*player, ligado(player->busName));
  if (!proxima.has_value()) {
    return;
  }
  if (player->temLoop) {
    (void)mpris.setLoopStatus(
        player->busName, *proxima == Repeticao::Faixa ? "Track" : *proxima == Repeticao::Lista ? "Playlist" : "None"
    );
    return;
  }
  m_player = *proxima == Repeticao::Faixa ? player->busName : std::string{};
  conferir(mpris);
}

void norvald::RepetirFaixa::conferir(MprisService& mpris) {
  m_relogio.stop();
  const auto it = mpris.players().find(m_player);
  if (m_player.empty() || it == mpris.players().end()) {
    m_player.clear(); // o app fechou: a repetição acaba com ele
    return;
  }
  std::int64_t espera = kMaiorEsperaMs;
  if (it->second.playbackStatus == "Playing") {
    const auto posicao = mpris.position(m_player).value_or(0);
    if (const auto e = esperaParaRepetir(posicao, it->second.lengthUs, it->second.rate); e.has_value()) {
      espera = *e;
    }
    if (espera == 0) {
      (void)mpris.setPosition(m_player, 0);
      espera = kFimMs;
    }
  }
  m_relogio.start(std::chrono::milliseconds(std::max<std::int64_t>(50, espera)), [this, &mpris] { conferir(mpris); });
}
