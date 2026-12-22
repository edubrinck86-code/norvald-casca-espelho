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
