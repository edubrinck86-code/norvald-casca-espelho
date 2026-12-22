#pragma once

// Norvald OS (13/12/2026): as notas das tarefas do Google guardam metadados do Muninn em linhas "chave:valor"
// (prioridade:alta, hora:10:00, cliente:client_…, nota:note_…). A tela mostra só o texto humano e, ao salvar,
// devolve os metadados intactos: quebrar essas linhas quebra o Muninn.

#include <string>
#include <string_view>
#include <vector>

namespace norvald::muninn {

  struct NotasSeparadas {
    std::string texto;              // o que a pessoa escreveu, sem as linhas de metadado
    std::vector<std::string> meta;  // as linhas "chave:valor", na ordem em que estavam
  };

  // Linha de metadado: chave em minúsculas (letras e _), dois-pontos e valor sem espaço.
  bool ehMetadado(std::string_view linha);

  NotasSeparadas separar(std::string_view notas);

  // Texto novo + metadados de antes, separados por uma linha em branco.
  std::string juntar(std::string_view texto, const std::vector<std::string>& meta);

} // namespace norvald::muninn
