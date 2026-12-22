#include "shell/norvald/pomodoro.h"

#include "notification/notifications.h"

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
