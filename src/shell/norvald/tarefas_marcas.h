#pragma once

// O que o Google Tasks não tem (prioridade, hora, etiqueta) vive em linhas "chave:valor" no fim das notas,
// as mesmas do Muninn. Linhas desconhecidas são sempre preservadas.

#include <string>
#include <string_view>
#include <vector>

namespace norvald::tarefas {

  struct Marcas {
    int prioridade = 4; // 1 a 4; 4 = sem prioridade
    std::string hora;   // "HH:MM" ou vazio
    std::vector<std::string> etiquetas;
    bool operator==(const Marcas&) const = default;
  };

  [[nodiscard]] Marcas lerMarcas(std::string_view notas);
  // o que a pessoa escreveu, sem as linhas de marca
  [[nodiscard]] std::string textoDasNotas(std::string_view notas);
  // notas novas: o texto e as marcas pedidas, mantendo o que mais havia
  [[nodiscard]] std::string escreverNotas(std::string_view antigas, std::string_view texto, const Marcas& marcas);

} // namespace norvald::tarefas
