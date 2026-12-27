#pragma once

// Norvald OS (22/12/2026), pedido dele: "continuar de onde parou, abrindo tudo que tava aberto onde estava aberto, por
// workspace". Parte pura: ler as janelas do Wayfire, guardar e casar cada janela nova com o lugar que era dela.
// Só entra o nome do app e o lugar; título de janela (documento, conversa) nunca vai para o arquivo.

#include <cstdint>
#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace norvald::sessao {

  struct Janela {
    std::uint64_t id = 0; // do Wayfire; não vai para o arquivo
    std::string app;
    std::string saida;
    int coluna = 0; // workspace na grade
    int linha = 0;
    int x = 0; // dentro do workspace
    int y = 0;
    int largura = 0;
    int altura = 0;
    unsigned bordas = 0; // encaixe: cima 1, baixo 2, esquerda 4, direita 8 (15 = maximizada)
    bool minimizada = false;

    bool operator==(const Janela&) const = default;
  };

  struct Saida {
    std::uint64_t id = 0;
    std::string nome;
    int largura = 0;
    int altura = 0;
    int coluna = 0; // workspace à vista
    int linha = 0;
  };

  [[nodiscard]] std::vector<Saida> lerSaidas(const nlohmann::json& listOutputs);
  [[nodiscard]] std::vector<Janela> lerJanelas(const nlohmann::json& listViews, const std::vector<Saida>& saidas);

  [[nodiscard]] nlohmann::json paraJson(const std::vector<Janela>& janelas);
  [[nodiscard]] std::vector<Janela> deJson(const nlohmann::json& j);
  [[nodiscard]] bool mesmoRetrato(const std::vector<Janela>& a, const std::vector<Janela>& b); // sem olhar o id

  // os apps a abrir, um por app, na ordem: os sites instalados do Chrome por último, porque o próprio Chrome pode
  // trazê-los de volta
  [[nodiscard]] std::vector<std::string> appsAAbrir(const std::vector<Janela>& janelas);
  [[nodiscard]] bool siteDoChrome(std::string_view app);
  // o app já está na partida do Wayfire ([autostart])? Então não se abre de novo, só se põe no lugar.
  [[nodiscard]] bool jaNaPartida(std::string_view exec, std::string_view wayfireIni);

  // tira de `faltam` e devolve o lugar guardado para uma janela nova desse app
  [[nodiscard]] std::optional<Janela> tomarLugar(std::vector<Janela>& faltam, std::string_view app);

  // nome do pedido de encaixe do Wayfire (grid/slot_*) ou nullptr se a janela era solta
  [[nodiscard]] const char* encaixeDe(unsigned bordas);
  // posição a pedir, em coordenadas do workspace à vista. `medida` é a janela como está (encaixada); solta usa a guardada
  // e, se a tela mudou de tamanho, é trazida para dentro.
  [[nodiscard]] nlohmann::json posicao(const Janela& guardada, const Saida& saida, const Janela& medida);

  // maximizada que não ocupa a área útil (o dock nasceu ou mudou depois dela): o pedido que a acerta, no mesmo workspace
  [[nodiscard]] std::vector<nlohmann::json>
  acertosDeMaximizada(const nlohmann::json& listViews, const nlohmann::json& listOutputs);

} // namespace norvald::sessao
