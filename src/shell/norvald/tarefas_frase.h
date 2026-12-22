#pragma once

// Adição rápida em pt-BR: "pagar luz amanhã 9h p1 #Casa @rua" vira título, data, hora, prioridade, lista e etiqueta.

#include "shell/norvald/tarefas_modelo.h"

#include <string>
#include <string_view>
#include <vector>

namespace norvald::tarefas {

  struct Frase {
    std::string titulo;
    std::string data;      // "AAAA-MM-DD" ou vazio
    std::string dataDita;  // como a pessoa escreveu ("amanhã", "15/12")
    std::string hora;      // "HH:MM" ou vazio
    int prioridade = 0;    // 0 = não disse
    std::string listaId;   // vazio = não disse ou não existe
    std::string listaNome;
    std::vector<std::string> etiquetas;
  };

  // minúsculas e sem acento (pt-BR), para comparar o que a pessoa digita
  [[nodiscard]] std::string semAcento(std::string_view s);

  [[nodiscard]] Frase lerFrase(std::string_view texto, std::string_view hoje,
                               const std::vector<ListaDeTarefas>& listas);

} // namespace norvald::tarefas
