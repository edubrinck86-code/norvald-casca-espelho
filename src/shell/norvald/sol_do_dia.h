#pragma once

// Norvald OS (20/12/2026): nascer e pôr do sol por latitude e longitude, para o "Segue o dia" do papel de parede.
// Antes os períodos eram horas fixas (5, 8, 17, 19 h) e o cartão prometia "nascer e pôr do sol daqui". Fórmula do
// nascer do sol (Wikipedia, "Sunrise equation"); erro de poucos minutos, de sobra para trocar um papel de parede.

#include "shell/norvald/papel_do_dia.h"

#include <optional>

namespace norvald {

  struct EventosDoSol {
    double nascerMin = 0.0; // minutos desde 0 h LOCAL da data, em [0, 1440)
    double porMin = 0.0;
  };

  class SolDoDia {
  public:
    // `desvioUtcSegundos` é o fuso da máquina (tm_gmtoff). nullopt perto dos polos, onde o sol não nasce ou não se põe
    [[nodiscard]] static std::optional<EventosDoSol> calcular(int ano, int mes, int dia, double latitude,
                                                              double longitude, int desvioUtcSegundos);

    // mesmos blocos do protótipo, ancorados no sol: amanhecer de 20 min antes até 2 h 30 depois do nascer; entardecer
    // de 1 h 30 antes até 30 min depois do pôr. Em Planalto (nascer 5 h 37, pôr 18 h 42) dá o que as horas fixas davam.
    [[nodiscard]] static Periodo periodo(double minutoLocal, const EventosDoSol& sol) noexcept;
  };

} // namespace norvald
