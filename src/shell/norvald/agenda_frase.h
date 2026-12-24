#pragma once

// Norvald OS: criação rápida em pt-BR ("reunião amanhã 15h às 16h"). Sem IA e sem rede: datas e horas saem
// do texto; o que sobra é o título.

#include "shell/norvald/agenda_tipos.h"

#include <optional>
#include <string>
#include <string_view>

namespace norvald::agenda {

  struct Frase {
    std::string titulo; // vazio se só havia data e hora
    std::optional<Dia> dia;
    std::optional<int> inicio; // minutos; sem hora = dia inteiro
    std::optional<int> fim;    // pode passar de 1440 (vira o dia seguinte)
    std::string origem;        // link norvald:// colado na frase; sai do título
  };

  [[nodiscard]] Frase lerFrase(std::string_view texto, Dia hoje);

} // namespace norvald::agenda
