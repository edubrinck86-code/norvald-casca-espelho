#pragma once

#include "compositors/wayfire/wayfire_frame_codec.h"
#include "compositors/wayfire/wayfire_workspace_state.h"
#include "compositors/workspace_backend.h"

#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

// Ponte de espaços de trabalho pelo IPC do Wayfire ($WAYFIRE_SOCKET). O Wayfire 0.9 não expõe ext-workspace, então
// esta é a fonte de espaços quando ele é o compositor. Duas conexões: uma síncrona para consultas e comandos, outra
// só de eventos (watch), que entra no poll da casca.
class WayfireWorkspaceBackend final : public WorkspaceBackend,
                                      public WorkspaceOutputNameResolver,
                                      public WorkspaceSocketConnector {
public:
  using OutputNameResolver = WorkspaceOutputNameResolver::Resolver;

  WayfireWorkspaceBackend() = default;
  ~WayfireWorkspaceBackend() override;

  bool connectSocket() override;
  void setOutputNameResolver(OutputNameResolver outputNameResolver) override;

  const char* backendName() const override { return "wayfire-ipc"; }
  bool isAvailable() const noexcept override { return m_queryFd >= 0 && m_watchFd >= 0; }
  void setChangeCallback(ChangeCallback callback) override { m_changeCallback = std::move(callback); }
  void activate(const std::string& id) override;
  void activateForOutput(wl_output* output, const std::string& id) override;
  void activateForOutput(wl_output* output, const Workspace& workspace) override;
  std::vector<Workspace> all() const override { return m_state.all(); }
  std::vector<Workspace> forOutput(wl_output* output) const override;
  std::unordered_map<std::string, std::vector<std::string>> appIdsByWorkspace(wl_output* output) const override;
  std::vector<WorkspaceWindow> workspaceWindows(wl_output* output) const override;
  void cleanup() override;

  int pollFd() const noexcept override { return m_watchFd; }
  void dispatchPoll(short revents) override;

  // Públicos para teste: alimentam o backend sem socket (mesmo caminho que o socket usa).
  bool applySnapshot(std::string_view outputsJson, std::string_view viewsJson);
  // Devolve true se o quadro era um evento que pede reler o estado.
  bool handleEventFrame(std::string_view json);

private:
  [[nodiscard]] std::string outputName(wl_output* output) const;
  [[nodiscard]] std::optional<nlohmann::json> request(const nlohmann::json& message);
  [[nodiscard]] bool openWatch(const std::string& path);
  bool refresh();
  void activateOnOutput(const std::string& outputName, const std::string& workspaceName);
  [[nodiscard]] std::string signature() const;
  void notifyIfChanged();

  OutputNameResolver m_outputNameResolver;
  compositors::wayfire::WayfireWorkspaceState m_state;
  compositors::wayfire::WayfireFrameCodec m_watchCodec;
  int m_queryFd = -1;
  int m_watchFd = -1;
  std::string m_lastSignature;
  ChangeCallback m_changeCallback;
};
