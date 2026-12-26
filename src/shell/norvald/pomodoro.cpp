#include "shell/norvald/pomodoro.h"

#include "notification/notifications.h"

Pomodoro& Pomodoro::instancia() {
  static Pomodoro unico;
  return unico;
}

std::chrono::system_clock::time_point Pomodoro::terminaEm() const {
  const auto agora = std::chrono::system_clock::now();
  return !m_fim.has_value() ? agora
                            : agora + std::chrono::duration_cast<std::chrono::system_clock::duration>(*m_fim - std::chrono::steady_clock::now());
}

void Pomodoro::comecar() {
  m_fim = std::chrono::steady_clock::now() + kFoco;
  m_timer.start(std::chrono::duration_cast<std::chrono::milliseconds>(kFoco), [this] { terminar(); });
  if (m_aoMudar) {
    m_aoMudar();
  }
}

void Pomodoro::parar() {
  m_timer.stop();
  m_fim.reset();
  if (m_aoMudar) {
    m_aoMudar();
  }
}

std::int64_t Pomodoro::minutosRestantes() const {
  if (!m_fim.has_value()) {
    return 0;
  }
  const auto falta = std::chrono::duration_cast<std::chrono::seconds>(*m_fim - std::chrono::steady_clock::now()).count();
  return falta <= 0 ? 0 : (falta + 59) / 60;
}

void Pomodoro::terminar() {
  m_fim.reset();
  notify::info("Norvald", "Pomodoro terminou", "25 min de foco. Hora de uma pausa.");
  if (m_aoMudar) {
    m_aoMudar();
  }
}
