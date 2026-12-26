#pragma once

#include "config/config_types.h"
#include "shell/session/session_duplo_clique.h"

#include <functional>
#include <mutex>
#include <string>
#include <string_view>

class CompositorPlatform;
class LockScreen;

struct SessionActionHooks {
  std::function<bool()> onLogout;
  std::function<bool()> onReboot;
  std::function<bool()> onShutdown;
  // Armed before Noctalia-initiated suspend so PrepareForSleep can skip lock-before-sleep.
  std::function<void()> onBeforePlainSuspend;
  std::function<void()> onPlainSuspendAborted;
};

class SessionActionRunner {
public:
  explicit SessionActionRunner(CompositorPlatform& platform, LockScreen& lockScreen, SessionActionHooks hooks = {});

  void setHooks(SessionActionHooks hooks);
  void setPowerConfig(const ShellSessionConfig::ShellSessionPowerConfig& power);
  // Janela que pede o "sim" antes de desligar, reiniciar ou sair (F2, 20/12). Recebe a ação e o que rodar se confirmar.
  using Confirmador = std::function<void(std::string acao, std::function<void()> executar)>;
  void setConfirmador(Confirmador confirmador);
  // Porta única de todos os caminhos (painel, IPC, lançador, tela de bloqueio): pede confirmação quando precisa.
  void invoke(const SessionPanelActionConfig& cfg) const;
  // Executa sem perguntar; só a janela de confirmação e os testes devem chamar.
  void invokeConfirmado(const SessionPanelActionConfig& cfg) const;
  bool lock() const;
  bool requestSuspendDetached() const;
  bool requestRebootDetached() const;
  bool requestRebootUefiDetached() const;
  bool requestShutdownDetached() const;
  bool lockThenSuspendDetached() const;

private:
  std::function<bool()> hookFor(std::string_view action) const;

  CompositorPlatform& m_platform;
  LockScreen& m_lockScreen;
  SessionActionHooks m_hooks;
  Confirmador m_confirmador;
  mutable SessionDuploClique m_duploClique;

  // Session power command resolution is used from UI threads and worker threads
  // (panel/IPC/lock-and-suspend), so keep it internally synchronized.
  mutable std::mutex m_powerMutex;
  mutable std::optional<std::string> m_suspendCommandOverride;
  mutable std::optional<std::string> m_rebootCommandOverride;
  mutable std::optional<std::string> m_shutdownCommandOverride;

  // Auto-detection cache: where to start scanning fallback variants next time.
  mutable std::optional<std::size_t> m_cachedSuspendAutoStartIdx;
  mutable std::optional<std::size_t> m_cachedRebootAutoStartIdx;
  mutable std::optional<std::size_t> m_cachedRebootUefiAutoStartIdx;
  mutable std::optional<std::size_t> m_cachedShutdownAutoStartIdx;
};
