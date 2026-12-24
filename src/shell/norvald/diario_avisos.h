#pragma once

// 24/12/2026 (ele: "deixa um registro, log… vc treina ele, depois vc retreina"): o que chegou e o que ele fez com cada
// aviso. Só anota, nunca decide. O texto da mensagem não entra: só marcas ("tinha urgente", "era só um up").
// Um arquivo por dia, legível só pelo dono, apagado depois de 90 dias.

#include "notification/notification.h"

#include <chrono>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <string>
#include <string_view>

namespace norvald {

  enum class MarcoDoAviso { Chegou, Abriu, Respondeu, Dispensou, Expirou, AppRetirou };

  struct MarcasDoAviso {
    bool urgente = false;
    bool up = false;
    bool pergunta = false;
    bool numero = false;
  };
  [[nodiscard]] MarcasDoAviso marcasDoAviso(std::string_view texto);

  // Só WhatsApp e E-mail têm pessoa no título; nos outros ele é conteúdo, e fica de fora ("").
  [[nodiscard]] std::string quemDoAviso(const Notification& aviso);

  class DiarioDeAvisos {
  public:
    using Agora = std::chrono::system_clock::time_point;
    static constexpr int kDiasGuardados = 90;

    explicit DiarioDeAvisos(std::filesystem::path pasta) : m_pasta(std::move(pasta)) {}

    void anotar(
        const Notification& aviso, MarcoDoAviso marco, bool naoPerturbe, Agora agora, const std::string& nivel = {},
        const std::string& motivo = {}
    );

  private:
    struct Vivo {
      std::uint32_t id = 0;
      std::string chave;
      Agora chegou;
      bool agiu = false;
    };
    void escrever(const std::string& linha, Agora agora);
    void faxina(std::chrono::year_month_day hoje) const;

    std::filesystem::path m_pasta;
    std::string m_dia;
    std::deque<Vivo> m_vivos; // os últimos avisos, para ligar o clique à chegada
  };

} // namespace norvald
