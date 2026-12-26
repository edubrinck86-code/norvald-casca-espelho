#pragma once

// Norvald OS (18/12/2026): saúde da bateria para a página Energia (só leitura). O UPower não informa os ciclos de carga;
// o kernel informa em /sys/class/power_supply/BAT*/cycle_count. Neste Mac não existe controle de limite de carga
// (charge_control_end_threshold), por isso a tela não oferece.

#include <optional>
#include <string>

namespace norvald {

  struct SaudeBateria {
    std::optional<int> saudePorcento; // capacidade cheia sobre a de fábrica
    std::optional<int> ciclos;
    bool conhecida() const { return saudePorcento.has_value() || ciclos.has_value(); }
    // "90% da capacidade de fábrica · 86 ciclos"; vazio se nada é conhecido
    std::string descricao() const;
  };

  class BateriaSaude {
  public:
    static SaudeBateria ler(const std::string& pastaPowerSupply = "/sys/class/power_supply");
  };

} // namespace norvald
