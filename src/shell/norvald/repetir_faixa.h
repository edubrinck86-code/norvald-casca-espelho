#pragma once

// 22/12/2026 (ele: "repetir o atual"): o Chrome, onde tocam o Apple Music e o YouTube, não oferece repetição para fora.
// Para esses a casca repete: perto do fim, volta a faixa ao começo. Parado ou desligado, não há relógio.

#include "core/timer_manager.h"

#include <cstdint>
#include <optional>
#include <string>

class MprisService;
struct MprisPlayerInfo;

namespace norvald {

  enum class Repeticao { Nao, Lista, Faixa };

  Repeticao repeticaoDe(const MprisPlayerInfo& player, bool pelaCasca);
  // O próximo estado do botão; nullopt quando o player não deixa repetir de jeito nenhum.
  std::optional<Repeticao> proximaRepeticao(const MprisPlayerInfo& player, bool pelaCasca);
  // Quanto esperar até olhar de novo; 0 = está no fim, voltar agora; nullopt = nada a repetir.
  std::optional<std::int64_t> esperaParaRepetir(std::int64_t posicaoUs, std::int64_t duracaoUs, double ritmo);

  class RepetirFaixa {
  public:
    static RepetirFaixa& instancia();

    [[nodiscard]] bool ligado(const std::string& busName) const { return !m_player.empty() && m_player == busName; }
    void alternar(MprisService& mpris); // o botão: aplica o próximo estado no player ativo

  private:
    void conferir(MprisService& mpris);

    std::string m_player;
    Timer m_relogio;
  };

} // namespace norvald
