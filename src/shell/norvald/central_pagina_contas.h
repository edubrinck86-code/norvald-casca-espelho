#pragma once

// Norvald OS (20/12/2026): Cofre e chaves › Contas conectadas (frente G4). Lista as contas das Contas on-line e
// reconecta; "Adicionar conta" abre a janela do GNOME (decisão 20/12: até o framework). Função solta, não membro:
// central_panel.h é reservado e a página só precisa dos dados e de dois ganchos.

#include "shell/norvald/contas_estado.h"
#include "shell/norvald/contas_online.h"

#include <functional>
#include <vector>

class Flex;

namespace norvald {

  struct ContasPaginaEntrada {
    ContasOnline* servico = nullptr;
    const std::vector<ContaOnline>* contas = nullptr;
    bool prontas = false;
    ContasEstado* estado = nullptr;
    float escala = 1.0F;
    // reconstrói a página depois do evento (papelDepois + refreshPanel, como a página de papel de parede)
    std::function<void()> refazer;
    // relê as contas (ContasOnline::listar) e depois chama refazer
    std::function<void()> reler;
    // a janela das Contas on-line abriu por cima; a Central se fecha
    std::function<void()> saiu;
  };

  // acrescenta os cartões da lista e do botão "Adicionar conta" a `pagina`
  void contasPaginaPreencher(Flex& pagina, const ContasPaginaEntrada& entrada);

} // namespace norvald
