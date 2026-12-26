#pragma once

// Peças que a lista, o quadro e o detalhe das Tarefas usam: o círculo de concluir, as cores e os botões.

#include "ui/controls/button.h"
#include "ui/palette.h"

#include <functional>
#include <memory>
#include <string>

class Label;
class Node;

namespace norvald::tarefas::pecas {

  [[nodiscard]] ColorSpec comAlfa(ColorSpec cor, float alfa);
  [[nodiscard]] ColorSpec corPrioridade(int p);
  // a data na cor do quanto ela aperta: atrasada, hoje, amanhã, depois
  [[nodiscard]] ColorSpec corData(const std::string& iso, const std::string& hoje);

  [[nodiscard]] std::unique_ptr<Label> texto(std::string s, float tamanho, ColorSpec cor, int linhas = 1,
                                             float grow = 0.0F);
  // o círculo na cor da prioridade; o ✓ aparece ao passar o mouse e fica nas feitas
  [[nodiscard]] std::unique_ptr<Button> circulo(int prioridade, bool feita, float s, std::function<void()> acao);
  // botão pequeno de contorno; `ligado` = destacado em cobre (o que foi entendido ou escolhido)
  [[nodiscard]] std::unique_ptr<Button> chip(std::string rotulo, bool ligado, float s, std::function<void()> acao,
                                             const char* glifo = nullptr);
  // texto em cobre que é botão ("Reagendar")
  [[nodiscard]] std::unique_ptr<Button> linkCobre(std::string rotulo, float s, std::function<void()> acao);
  [[nodiscard]] std::unique_ptr<Button> iconeBotao(const char* glifo, float s, std::function<void()> acao,
                                                   bool ativo = true);
  [[nodiscard]] std::unique_ptr<Node> fio();

} // namespace norvald::tarefas::pecas
