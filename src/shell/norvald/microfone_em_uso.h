#pragma once

// Norvald OS (20/12/2026, G6): decide se algo está gravando o microfone, a partir dos fluxos de captura
// que o PipeWire já classificou. Fica separada do widget para ser testada sem PipeWire nem tela.

#include <string>
#include <vector>

namespace norvald {

  struct FluxoCaptura {
    std::string app;
    bool ehMicrofone = true; // false: câmera ou tela (não acende o indicador de microfone)
  };

  // Verdadeiro se existe ao menos um fluxo de microfone com app identificado.
  bool microfoneEmUso(const std::vector<FluxoCaptura>& fluxos);

  // Nomes, sem repetição e em ordem, dos apps que gravam o microfone.
  std::vector<std::string> appsGravandoMicrofone(const std::vector<FluxoCaptura>& fluxos);

  // Texto da dica do indicador: "Microfone em uso por X, Y".
  std::string dicaMicrofone(const std::vector<FluxoCaptura>& fluxos);

} // namespace norvald
