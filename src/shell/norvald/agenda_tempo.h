#pragma once

// Norvald OS: datas da Agenda. Fuso IANA por std::chrono (o horário de verão sai de graça); semana começa no
// domingo, como no protótipo.

#include "shell/norvald/agenda_tipos.h"

#include <optional>
#include <string>
#include <string_view>

namespace norvald::agenda {

  using Fuso = const std::chrono::time_zone*;

  // O fuso da máquina; UTC se o sistema não souber dizer.
  [[nodiscard]] Fuso fusoLocal();

  struct HoraLocal {
    Dia dia{};
    int minuto = 0; // desde a meia-noite, hora de parede
  };

  [[nodiscard]] HoraLocal paraLocal(Fuso fuso, Instante t);
  // Hora que não existe (salto do horário de verão) vira o instante do salto; hora repetida, a primeira.
  [[nodiscard]] Instante paraInstante(Fuso fuso, Dia dia, int minuto);

  [[nodiscard]] Dia dia(int ano, unsigned mes, unsigned d);
  [[nodiscard]] std::chrono::year_month_day civil(Dia d);
  [[nodiscard]] unsigned diaDaSemana(Dia d); // 0 = domingo
  [[nodiscard]] Dia inicioDaSemana(Dia d);
  [[nodiscard]] Dia inicioDaGradeDoMes(Dia d); // domingo da semana do dia 1
  [[nodiscard]] Dia somarMeses(Dia d, int meses); // prende no último dia do mês

  // Primeiro e último dia que o evento ocupa na tela.
  struct FaixaDeDias {
    Dia primeiro{};
    Dia ultimo{};
  };
  [[nodiscard]] FaixaDeDias diasDoEvento(const Evento& e, Fuso fuso);

  [[nodiscard]] std::string isoData(Dia d);                        // 2026-12-21
  [[nodiscard]] std::optional<Dia> deIsoData(std::string_view s);  // aceita só AAAA-MM-DD válido
  [[nodiscard]] std::string rfc3339(Fuso fuso, Instante t);        // 2026-12-21T15:00:00-03:00
  [[nodiscard]] std::string rotuloFuso(Fuso fuso, Instante t);     // GMT-03

  [[nodiscard]] std::string_view nomeDoMes(unsigned mes); // 1..12, minúsculo
  [[nodiscard]] std::string_view diaCurto(unsigned dds);  // "dom"
  [[nodiscard]] std::string_view diaLongo(unsigned dds);  // "domingo"
  [[nodiscard]] std::string horaCurta(int minuto);        // 15h, 15:30
  [[nodiscard]] std::string horaCheia(int minuto);        // 15:00
  [[nodiscard]] std::optional<int> lerHora(std::string_view s); // "15", "15h30", "15:30"
  [[nodiscard]] std::optional<Dia> lerData(std::string_view s, Dia hoje); // "21/12", "21/12/2026", ISO

  [[nodiscard]] std::string tituloDaSemana(Dia primeiro, Dia ultimo); // "dezembro de 2026" ou "dez. – jan. de 2027"
  [[nodiscard]] std::string dataPorExtenso(Dia d);                    // "quarta-feira, 2 de dezembro"
  // "quarta-feira, 2 de dezembro · 15:00 – 16:00"; dias diferentes mostram os dois.
  [[nodiscard]] std::string quandoDoEvento(const Evento& e, Fuso fuso);

} // namespace norvald::agenda
