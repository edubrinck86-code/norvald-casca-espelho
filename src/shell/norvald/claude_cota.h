#pragma once

// Norvald OS (14/12/2026): a cota do Claude em tempo real, lida do menu do ícone do app do Claude na bandeja.
// O app já publica os números dele no menu ("Limite de 5 horas: 61% · reinicia em 14 de dez., 13:50"); a casca
// só lê pelo D-Bus, sem token e sem endpoint não oficial (pedido dele: real, não estimado).
// Leitor separado da tela para ter teste: o texto é do app e pode mudar de formato numa atualização.

#include <optional>
#include <string>
#include <vector>

namespace norvald::cota {

  struct Janela {
    std::string nome;   // "Limite de 5 horas", "Semanal · todos os modelos"
    int porcento = 0;   // 0–100
    std::string renova; // "14 de dez., 13:50"; vazio se o app não disse
  };

  // uma linha do menu → janela de cota; nullopt se a linha não é de cota (Mostrar aplicativo, Sair…)
  [[nodiscard]] std::optional<Janela> lerLinha(const std::string& rotulo);

  // todas as linhas do menu → as janelas encontradas, na ordem do menu
  [[nodiscard]] std::vector<Janela> ler(const std::vector<std::string>& rotulos);

} // namespace norvald::cota
