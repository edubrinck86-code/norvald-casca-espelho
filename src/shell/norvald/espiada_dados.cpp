#include "shell/norvald/espiada_dados.h"

#include "time/time_format.h"
#include "util/string_utils.h"

#include <algorithm>
#include <ctime>
#include <format>

namespace norvald::espiada {

  namespace {
    std::tm local(std::chrono::system_clock::time_point t) {
      const std::time_t tt = std::chrono::system_clock::to_time_t(t);
      std::tm out{};
      localtime_r(&tt, &out);
      return out;
    }

    bool mesmoDia(const std::tm& a, const std::tm& b) { return a.tm_year == b.tm_year && a.tm_yday == b.tm_yday; }

    std::string relogio(const std::tm& t) { return std::format("{:02}:{:02}", t.tm_hour, t.tm_min); }
  } // namespace

  Proximo proximo(const std::vector<CalendarEvent>& eventos, std::chrono::system_clock::time_point agora) {
    std::vector<const CalendarEvent*> vindos;
    for (const auto& ev : eventos) {
      if (!ev.declined && !ev.allDay && ev.end > agora) {
        vindos.push_back(&ev);
      }
    }
    Proximo p;
    if (vindos.empty()) {
      return p;
    }
    std::ranges::stable_sort(vindos, {}, &CalendarEvent::start);
    const CalendarEvent& ev = *vindos.front();
    const std::tm comeca = local(ev.start);
    p.ha = true;
    p.titulo = ev.title;
    const std::string horas = relogio(comeca) + " às " + relogio(local(ev.end));
    p.horario = mesmoDia(comeca, local(agora))
        ? "Das " + horas
        : std::format("{:02}/{:02}, das {}", comeca.tm_mday, comeca.tm_mon + 1, horas);
    const bool andando = ev.start <= agora;
    // em andamento, conta o que falta para acabar; arredonda para cima: "1 min" até começar de fato
    const auto falta = std::chrono::ceil<std::chrono::minutes>((andando ? ev.end : ev.start) - agora).count();
    if (falta < 60) {
      p.numero = std::to_string(falta);
      p.unidade = andando ? "min p/ fim" : "min";
      p.fracaoDaHora = static_cast<float>(falta) / 60.0F;
    } else if (falta < 24 * 60) {
      p.numero = std::to_string(falta / 60);
      p.unidade = andando ? "h p/ fim" : "h";
    } else {
      p.numero = std::to_string(falta / (24 * 60));
      p.unidade = falta / (24 * 60) == 1 ? "dia" : "dias";
    }
    if (vindos.size() > 1) {
      const std::tm outro = local(vindos[1]->start);
      if (mesmoDia(outro, comeca)) {
        p.depois = "Depois, às " + relogio(outro) + ", " + vindos[1]->title;
      }
    }
    return p;
  }

  Tempo tempo(std::int64_t posicaoUs, std::int64_t duracaoUs) {
    constexpr std::int64_t kSegundo = 1000000;
    constexpr std::int64_t kDia = 24 * 3600 * kSegundo; // transmissão ao vivo costuma vir com duração absurda
    if (duracaoUs < kSegundo || duracaoUs >= kDia) {
      return {};
    }
    const std::int64_t pos = std::clamp<std::int64_t>(posicaoUs, 0, duracaoUs);
    return {
        .passado = formatClockTime(pos / kSegundo),
        .total = formatClockTime(duracaoUs / kSegundo),
        .fracao = static_cast<float>(static_cast<double>(pos) / static_cast<double>(duracaoUs)),
        .ha = true,
    };
  }

  Tom tom(const Notification& aviso) {
    if (aviso.urgency == Urgency::Critical) {
      return Tom::Urgente;
    }
    const std::string quem = StringUtils::toLower(aviso.appName + " " + aviso.desktopEntry.value_or(""));
    return quem.contains("whatsapp") || quem.contains("zaptide") ? Tom::Zap : Tom::Comum;
  }

} // namespace norvald::espiada
