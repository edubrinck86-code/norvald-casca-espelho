#pragma once

#include <filesystem>
#include <optional>

namespace norvald::entrada {

  // Bateria e Wi-Fi do canto da tela de entrada. Lidos do /sys: antes de entrar não há sessão nem barra para perguntar.
  struct SinaisMaquina {
    std::optional<double> bateria; // 0 a 100; vazio = sem bateria
    bool carregando = false;
    std::optional<bool> wifi; // ligado a uma rede; vazio = sem placa

    [[nodiscard]] static SinaisMaquina ler(const std::filesystem::path& classe = "/sys/class");
    bool operator==(const SinaisMaquina&) const = default;
  };

} // namespace norvald::entrada
