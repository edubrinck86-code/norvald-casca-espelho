// Norvald OS (14/12/2026): o leitor da cota do Claude a partir dos rótulos reais do menu do app (lidos nesse dia).
#include "shell/norvald/claude_cota.h"

#include <cassert>
#include <cstdio>

int main() {
  using norvald::cota::ler;
  using norvald::cota::lerLinha;

  const auto cinco = lerLinha("Limite de 5 horas: 61% \xC2\xB7 reinicia em 14 de dez., 13:50");
  assert(cinco.has_value());
  assert(cinco->nome == "Limite de 5 horas");
  assert(cinco->porcento == 61);
  assert(cinco->renova == "14 de dez., 13:50");

  // o nome também tem o ponto do meio; o separador da renovação é o último
  const auto semana = lerLinha("Semanal \xC2\xB7 todos os modelos: 56% \xC2\xB7 reinicia em 18 de dez., 9:00");
  assert(semana.has_value());
  assert(semana->nome == "Semanal \xC2\xB7 todos os modelos");
  assert(semana->porcento == 56);
  assert(semana->renova == "18 de dez., 9:00");

  // sem a renovação, e linhas que não são de cota
  const auto sem = lerLinha("Limite de 5 horas: 0%");
  assert(sem.has_value() && sem->porcento == 0 && sem->renova.empty());
  assert(!lerLinha("Mostrar aplicativo").has_value());
  assert(!lerLinha("Plano Pro").has_value());
  assert(!lerLinha("Sair").has_value());

  const auto todas = ler({"Mostrar aplicativo", "Abrir Quick Entry", "Plano Pro",
                          "Limite de 5 horas: 40% \xC2\xB7 reinicia em 14 de dez., 13:50",
                          "Semanal \xC2\xB7 todos os modelos: 54% \xC2\xB7 reinicia em 18 de dez., 9:00",
                          "Reiniciar o Claude", "Sair"});
  assert(todas.size() == 2);
  assert(todas[0].porcento == 40 && todas[1].porcento == 54);

  std::puts("TESTE-OK");
  return 0;
}
