#pragma once

// Norvald OS (21/12/2026, UX v4): a prateleira como lugar de passagem. O Arquivos (Cmd+C / Cmd+X) guarda aqui e
// cola de volta (Cmd+V). Interface fixa combinada com a frente do Arquivos; o que vem depois da linha "extras" é
// só da prateleira.

#include <functional>
#include <string>
#include <vector>

namespace norvald::prateleira {

  // Pousa em Copiados e mostra por ~2 s. 26/12: não vai mais para Guardados, que é só o que a pessoa fixou; cada Cmd+C
  // deixava um arquivo lá para sempre.
  void guardar(const std::string& caminho, bool recortado);
  [[nodiscard]] const std::vector<std::string>& emTransito(); // o último primeiro
  [[nodiscard]] std::vector<std::string> recortados();
  void soltarRecortados(); // depois de colar: tira da prateleira

  // ---- extras (só da prateleira) ----
  [[nodiscard]] bool ehRecortado(const std::string& caminho);
  void esquecer(const std::string& caminho); // o item saiu da prateleira (✕ ou Limpar): deixa de ser recortado
  // a prateleira (painel) liga isto; mostrar = true abre por ~2 s, false só redesenha. Sem painel, nada acontece
  // (é o caso dos testes).
  std::function<void(bool mostrar)>& ganchoPrateleira();

} // namespace norvald::prateleira
