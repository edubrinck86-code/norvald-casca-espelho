#include "shell/norvald/nivel_do_aviso.h"

#include "shell/norvald/tarefas_frase.h"

#include <algorithm>
#include <format>
#include <utility>

namespace norvald {

  namespace {
    bool eDoZap(const Notification& n) {
      return tarefas::semAcento(n.appName + " " + n.desktopEntry.value_or("")).find("whatsapp") != std::string::npos;
    }

    // o WhatsApp mostra o número no lugar do nome de quem não está nos contatos
    bool eNumero(const std::string& quem) {
      return std::ranges::all_of(quem, [](char c) { return (c >= '0' && c <= '9') || std::string_view("+-() ").contains(c); });
    }
  } // namespace

  const char* nomeDoNivel(Nivel n) {
    switch (n) {
    case Nivel::Agora: return "agora";
    case Nivel::Quieto: return "quieto";
    case Nivel::Guardado: return "guardado";
    }
    return "";
  }

  TomDoAviso tomDoAviso(const Notification& aviso) {
    const bool zap = eDoZap(aviso);
    const auto m = marcasDoAviso(aviso.body);
    if (aviso.urgency == Urgency::Critical || (zap && !eNumero(aviso.summary) && (m.urgente || m.up))) {
      return TomDoAviso::Urgente;
    }
    return zap ? TomDoAviso::Zap : TomDoAviso::Comum;
  }

  Parecer NivelDoAviso::chegou(const Notification& aviso, Agora agora) {
    if (aviso.urgency == Urgency::Critical) {
      return {Nivel::Agora, "o app marcou como crítico"};
    }
    const auto quem = quemDoAviso(aviso);
    if (quem.empty()) {
      return aviso.urgency == Urgency::Low ? Parecer{Nivel::Guardado, "o app disse que não tem pressa"}
                                           : Parecer{Nivel::Agora, "sem regra para este app"};
    }
    if (!eDoZap(aviso)) {
      return {Nivel::Quieto, "e-mail"}; // "urgente" em e-mail é isca: não pesa
    }
    auto& vezes = m_semResposta[quem];
    std::erase_if(vezes, [&](Agora t) { return agora - t > kJanela; });
    vezes.push_back(agora);
    if (eNumero(quem)) {
      return {Nivel::Quieto, "número fora dos contatos"};
    }
    const auto m = marcasDoAviso(aviso.body);
    if (m.urgente || m.up) {
      return {Nivel::Agora, m.urgente ? "disse urgente" : "mandou up"};
    }
    if (std::cmp_greater_equal(vezes.size(), kInsistencia)) {
      return {Nivel::Agora, std::format("{} mensagens sem resposta", vezes.size())};
    }
    return {Nivel::Agora, "contato"};
  }

  void NivelDoAviso::atendido(const Notification& aviso) { m_semResposta.erase(quemDoAviso(aviso)); }

} // namespace norvald
