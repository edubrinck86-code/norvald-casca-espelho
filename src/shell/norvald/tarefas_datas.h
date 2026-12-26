#pragma once

// Datas das tarefas: sempre "AAAA-MM-DD" no fuso da pessoa, que é o que o Google Tasks guarda (só o dia).

#include <optional>
#include <string>
#include <string_view>

namespace norvald::tarefas {

  [[nodiscard]] std::string hojeIso();
  // "" se a data não existe (31/02)
  [[nodiscard]] std::string isoDe(int ano, int mes, int dia);
  [[nodiscard]] std::string somarDias(std::string_view iso, int dias);
  // b - a, em dias; 0 se alguma não é data
  [[nodiscard]] int diasEntre(std::string_view a, std::string_view b);
  [[nodiscard]] int diaDaSemana(std::string_view iso); // 0 = domingo
  [[nodiscard]] int anoDe(std::string_view iso);
  [[nodiscard]] int mesDe(std::string_view iso);
  [[nodiscard]] int diaDe(std::string_view iso);

  [[nodiscard]] const char* nomeDoDia(int diaDaSemana); // "quarta"
  [[nodiscard]] const char* nomeDoMes(int mes);         // "dezembro" (1–12)
  [[nodiscard]] std::string diaCurto(std::string_view iso); // "2 dez."

  // "Hoje", "Amanhã", "sexta" (próximos 6 dias) ou "2 dez."
  [[nodiscard]] std::string rotuloData(std::string_view iso, std::string_view hoje);

  // o dia local de um horário RFC 3339 em UTC ("2026-12-02T01:00:00.000Z" é dia 1 em Brasília)
  [[nodiscard]] std::string diaLocalDe(std::string_view rfc3339);

} // namespace norvald::tarefas
