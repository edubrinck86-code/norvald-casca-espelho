#pragma once

// 21/12/2026 (v4, U2): o que os três cartões da ilha espiada dizem, sem tela: o Próximo compromisso (hora, título,
// "daqui a 11 h", e o fio de cobre do dia) e o resumo dos Avisos. Funções puras, para teste.

#include "calendar/calendar_types.h"

#include <chrono>
#include <optional>
#include <string>
#include <vector>

namespace norvald {

  struct ProximoCompromisso {
    bool ha = false;
    bool emAndamento = false;
    std::string hora;   // "14:00"
    std::string titulo; // "Python e inglês"
    std::string quando; // "daqui a 11 h", "daqui a 25 min", "em andamento"
  };

  // O compromisso em andamento, ou o que começa primeiro depois de `agora`. Ignora recusados e os de dia todo.
  ProximoCompromisso proximoCompromisso(const std::vector<CalendarEvent>& eventos,
                                        std::chrono::system_clock::time_point agora);

  // A página Próximo da ilha (25/12): o que falta em número e unidade, o horário e o que vem depois no mesmo dia.
  struct FichaProximo {
    bool ha = false;
    std::string titulo;
    std::string numero;        // "15"
    std::string unidade;       // "min", "h", "dias"
    std::string horario;       // "Das 18:35 às 19:35"
    std::string depois;        // "Depois, às 21:00, Filme na sala"; vazio se não há
    float fracaoDaHora = 0.0F; // parte da última hora que ainda falta
  };
  FichaProximo fichaProximo(const std::vector<CalendarEvent>& eventos, std::chrono::system_clock::time_point agora);

  // A agenda da ilha (22/12): um dia por vez, na hora local, sem os recusados e na ordem do dia (dia todo primeiro).
  std::chrono::year_month_day diaLocal(std::chrono::system_clock::time_point t);
  std::vector<const CalendarEvent*> compromissosDoDia(const std::vector<CalendarEvent>& eventos,
                                                      std::chrono::year_month_day dia);
  // O dia com compromisso mais próximo antes (passo < 0) ou depois de `dia`; vazio se não há.
  std::optional<std::chrono::year_month_day> diaVizinhoComCompromisso(const std::vector<CalendarEvent>& eventos,
                                                                      std::chrono::year_month_day dia, int passo);

  // "agora", "daqui a 25 min", "daqui a 11 h", "daqui a 2 d". `minutos` é o que falta (negativo = já começou).
  std::string textoQuando(long long minutos);

  // Quanto do dia (meia-noite a meia-noite, hora local) já passou, de 0 a 1: o fio de cobre do cartão Próximo.
  double fracaoDoDia(std::chrono::system_clock::time_point agora);

  struct ResumoAvisos {
    std::string numero;  // "3"
    std::string legenda; // "novos" / "novo"
    std::string ultimo;  // o título do mais recente; sem aviso nenhum, "Tudo em dia"
  };
  ResumoAvisos resumoAvisos(int novos, const std::string& ultimoTitulo);

  // 22/12 (ele: "tirar o ícone de bateria"): a bateria só entra na ilha quando está acabando.
  constexpr double kBateriaBaixa = 20.0;
  constexpr bool bateriaPedeAtencao(bool presente, double porcento) { return presente && porcento <= kBateriaBaixa; }

  // Chuva pelo código WMO: garoa, chuva, pancadas e trovoada (não neve nem névoa). A ilha espiada ganha gotas no vidro.
  constexpr bool codigoDeChuva(int codigo) {
    return (codigo >= 51 && codigo <= 67) || (codigo >= 80 && codigo <= 82) || (codigo >= 95 && codigo <= 99);
  }

} // namespace norvald
