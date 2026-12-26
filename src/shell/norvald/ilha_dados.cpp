#include "shell/norvald/ilha_dados.h"

#include <algorithm>
#include <ctime>
#include <format>

namespace norvald {

  namespace {
    std::tm local(std::chrono::system_clock::time_point t) {
      const std::time_t tt = std::chrono::system_clock::to_time_t(t);
      std::tm out{};
      localtime_r(&tt, &out);
      return out;
    }
  } // namespace

  std::chrono::year_month_day diaLocal(std::chrono::system_clock::time_point t) {
    const std::tm l = local(t);
    return {std::chrono::year(l.tm_year + 1900), std::chrono::month(static_cast<unsigned>(l.tm_mon + 1)),
            std::chrono::day(static_cast<unsigned>(l.tm_mday))};
  }

  std::vector<const CalendarEvent*> compromissosDoDia(const std::vector<CalendarEvent>& eventos,
                                                      std::chrono::year_month_day dia) {
    std::vector<const CalendarEvent*> doDia;
    for (const auto& ev : eventos) {
      if (!ev.declined && diaLocal(ev.start) == dia) doDia.push_back(&ev);
    }
    std::ranges::stable_sort(doDia, [](const CalendarEvent* a, const CalendarEvent* b) {
      return a->allDay != b->allDay ? a->allDay : a->start < b->start;
    });
    return doDia;
  }

  std::optional<std::chrono::year_month_day> diaVizinhoComCompromisso(const std::vector<CalendarEvent>& eventos,
                                                                      std::chrono::year_month_day dia, int passo) {
    std::optional<std::chrono::year_month_day> melhor;
    for (const auto& ev : eventos) {
      if (ev.declined) continue;
      const auto d = diaLocal(ev.start);
      if (passo < 0 ? d >= dia : d <= dia) continue;
      if (!melhor.has_value() || (passo < 0 ? d > *melhor : d < *melhor)) melhor = d;
    }
    return melhor;
  }

  std::string textoQuando(long long minutos) {
    if (minutos <= 0) {
      return "agora";
    }
    if (minutos < 60) {
      return std::format("daqui a {} min", minutos);
    }
    if (minutos < 24 * 60) {
      return std::format("daqui a {} h", minutos / 60);
    }
    return std::format("daqui a {} d", minutos / (24 * 60));
  }

  ProximoCompromisso proximoCompromisso(const std::vector<CalendarEvent>& eventos,
                                        std::chrono::system_clock::time_point agora) {
    const CalendarEvent* escolhido = nullptr;
    for (const auto& ev : eventos) {
      if (ev.declined || ev.allDay || ev.end <= agora) {
        continue;
      }
      // em andamento ganha de qualquer futuro; entre iguais, o que começou/começa primeiro
      const bool andando = ev.start <= agora;
      const bool escolhidoAndando = escolhido != nullptr && escolhido->start <= agora;
      if (escolhido == nullptr || (andando && !escolhidoAndando) ||
          (andando == escolhidoAndando && ev.start < escolhido->start)) {
        escolhido = &ev;
      }
    }
    ProximoCompromisso p;
    if (escolhido == nullptr) {
      return p;
    }
    p.ha = true;
    p.emAndamento = escolhido->start <= agora;
    const std::tm t = local(escolhido->start);
    p.hora = std::format("{:02}:{:02}", t.tm_hour, t.tm_min);
    p.titulo = escolhido->title;
    p.quando = p.emAndamento
                   ? "em andamento"
                   : textoQuando(std::chrono::duration_cast<std::chrono::minutes>(escolhido->start - agora).count());
    return p;
  }

  FichaProximo fichaProximo(const std::vector<CalendarEvent>& eventos, std::chrono::system_clock::time_point agora) {
    std::vector<const CalendarEvent*> vindos;
    for (const auto& ev : eventos) {
      if (!ev.declined && !ev.allDay && ev.end > agora) {
        vindos.push_back(&ev);
      }
    }
    FichaProximo f;
    if (vindos.empty()) {
      return f;
    }
    std::ranges::stable_sort(vindos, {}, &CalendarEvent::start);
    const auto relogio = [](std::chrono::system_clock::time_point t) {
      const std::tm l = local(t);
      return std::format("{:02}:{:02}", l.tm_hour, l.tm_min);
    };
    const CalendarEvent& ev = *vindos.front();
    f.ha = true;
    f.titulo = ev.title;
    const auto dia = diaLocal(ev.start);
    const std::string horas = std::format("{} às {}", relogio(ev.start), relogio(ev.end));
    f.horario = dia == diaLocal(agora) ? "Das " + horas
                                       : std::format("{:02}/{:02}, das {}", static_cast<unsigned>(dia.day()),
                                                     static_cast<unsigned>(dia.month()), horas);
    const bool andando = ev.start <= agora;
    // em andamento, conta o que falta para acabar; arredonda para cima: "1 min" até começar de fato
    const auto falta = std::chrono::ceil<std::chrono::minutes>((andando ? ev.end : ev.start) - agora).count();
    if (falta < 60) {
      f.numero = std::to_string(falta);
      f.unidade = andando ? "min p/ fim" : "min";
    } else if (falta < 24 * 60) {
      f.numero = std::to_string(falta / 60);
      f.unidade = andando ? "h p/ fim" : "h";
    } else {
      f.numero = std::to_string(falta / (24 * 60));
      f.unidade = falta / (24 * 60) == 1 ? "dia" : "dias";
    }
    f.fracaoDaHora = falta < 60 ? static_cast<float>(falta) / 60.0F : 0.0F;
    if (vindos.size() > 1 && diaLocal(vindos[1]->start) == dia) {
      f.depois = std::format("Depois, às {}, {}", relogio(vindos[1]->start), vindos[1]->title);
    }
    return f;
  }

  double fracaoDoDia(std::chrono::system_clock::time_point agora) {
    const std::tm t = local(agora);
    const double segundos = t.tm_hour * 3600.0 + t.tm_min * 60.0 + t.tm_sec;
    return std::clamp(segundos / 86400.0, 0.0, 1.0);
  }

  ResumoAvisos resumoAvisos(int novos, const std::string& ultimoTitulo) {
    ResumoAvisos r;
    novos = std::max(novos, 0);
    r.numero = std::to_string(novos);
    r.legenda = novos == 1 ? "novo" : "novos";
    r.ultimo = ultimoTitulo.empty() ? "Tudo em dia" : ultimoTitulo;
    return r;
  }

} // namespace norvald
