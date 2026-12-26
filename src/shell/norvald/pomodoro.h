#pragma once

// Norvald OS (13/12/2026): o Pomodoro do painel rápido. Vive com a casca, não com o painel aberto:
// avisa no fim mesmo com o painel fechado (antes era um arquivo vigiado por um plugin, a cada segundo).

#include "core/timer_manager.h"

#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>

class Pomodoro {
public:
  static constexpr std::chrono::minutes kFoco{25};

  // um só: o painel Sistema e a página Foco da ilha mostram o mesmo
  static Pomodoro& instancia();

  void comecar();
  void parar();
  bool rodando() const noexcept { return m_fim.has_value(); }
  // minutos que faltam, arredondados para cima (0 quando parado)
  std::int64_t minutosRestantes() const;
  std::chrono::system_clock::time_point terminaEm() const;
  void aoMudar(std::function<void()> callback) { m_aoMudar = std::move(callback); }

private:
  void terminar();

  Timer m_timer;
  std::optional<std::chrono::steady_clock::time_point> m_fim;
  std::function<void()> m_aoMudar;
};
