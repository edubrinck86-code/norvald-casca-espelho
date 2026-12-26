#pragma once

// O vigia-chefe, sem IA (24/12/2026): que nível cada aviso merece, e o motivo em palavras. Na dúvida, sobe.
// Por ora só vai para o diário: a tela não muda até a conta mostrar que ele acerta.

#include "notification/notification.h"
#include "shell/norvald/diario_avisos.h"

#include <chrono>
#include <string>
#include <unordered_map>
#include <vector>

namespace norvald {

  enum class Nivel { Agora, Quieto, Guardado };
  [[nodiscard]] const char* nomeDoNivel(Nivel n);

  struct Parecer {
    Nivel nivel = Nivel::Agora;
    std::string motivo;
  };

  // A cor do brilho do aviso (25/12/2026). "Urgente" num e-mail é isca e não conta: só o app que marca crítico, ou o
  // WhatsApp que diz urgente ou manda "up".
  enum class TomDoAviso { Comum, Zap, Urgente };
  [[nodiscard]] TomDoAviso tomDoAviso(const Notification& aviso);

  class NivelDoAviso {
  public:
    using Agora = std::chrono::system_clock::time_point;
    static constexpr int kInsistencia = 3;
    static constexpr std::chrono::minutes kJanela{30};

    [[nodiscard]] Parecer chegou(const Notification& aviso, Agora agora);
    void atendido(const Notification& aviso); // ele abriu ou respondeu: a contagem de insistência recomeça

  private:
    std::unordered_map<std::string, std::vector<Agora>> m_semResposta;
  };

} // namespace norvald
