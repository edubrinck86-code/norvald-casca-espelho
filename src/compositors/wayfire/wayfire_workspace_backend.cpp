#include "compositors/wayfire/wayfire_workspace_backend.h"

#include "compositors/unix_socket.h"
#include "core/log.h"

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <nlohmann/json.hpp>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

namespace {

  constexpr Logger kLog("workspace_wayfire");

  // Mesmos nomes que o plugin ipc-rules do Wayfire 0.9 registra (conferido em ipc-events.hpp, v0.9.0). O watch
  // ignora silenciosamente nomes que não conhece, então um nome errado só deixaria de avisar.
  constexpr std::string_view kWatchRequest =
      R"({"method":"window-rules/events/watch","data":{"events":["wset-workspace-changed","output-wset-changed",)"
      R"("view-mapped","view-unmapped","view-workspace-changed","view-wset-changed","view-set-output",)"
      R"("view-sticky","view-geometry-changed","output-added","output-removed"]}})";

  bool readInto(int fd, compositors::wayfire::WayfireFrameCodec& codec, std::chrono::steady_clock::time_point deadline) {
    char buffer[4096];
    while (true) {
      if (!compositors::waitForSocket(fd, POLLIN, deadline)) {
        return false;
      }
      const ssize_t n = ::recv(fd, buffer, sizeof(buffer), 0);
      if (n < 0 && errno == EINTR) {
        continue;
      }
      if (n <= 0) {
        return false;
      }
      return codec.feed(std::string_view(buffer, static_cast<std::size_t>(n)));
    }
  }

} // namespace

WayfireWorkspaceBackend::~WayfireWorkspaceBackend() { cleanup(); }

void WayfireWorkspaceBackend::setOutputNameResolver(OutputNameResolver outputNameResolver) {
  m_outputNameResolver = std::move(outputNameResolver);
}

bool WayfireWorkspaceBackend::connectSocket() {
  if (isAvailable()) {
    return true;
  }
  const char* env = std::getenv("WAYFIRE_SOCKET");
  if (env == nullptr || env[0] == '\0') {
    return false;
  }
  const std::string path = env;
  cleanup();

  m_queryFd = compositors::connectUnixSocket(path, 0, compositors::kIpcRequestTimeout);
  if (m_queryFd < 0) {
    kLog.warn("failed to connect to wayfire IPC {}: {}", path, std::strerror(errno));
    return false;
  }
  if (!refresh() || m_state.empty() || !openWatch(path)) {
    kLog.warn("wayfire IPC at {} is not usable for workspaces (plugins ipc and ipc-rules are required)", path);
    cleanup();
    return false;
  }
  m_lastSignature = signature();
  kLog.info("connected to wayfire IPC at {}", path);
  return true;
}

bool WayfireWorkspaceBackend::openWatch(const std::string& path) {
  m_watchFd = compositors::connectUnixSocket(path, 0, compositors::kIpcRequestTimeout);
  if (m_watchFd < 0) {
    return false;
  }
  if (!compositors::sendAll(m_watchFd, compositors::wayfire::WayfireFrameCodec::encode(kWatchRequest))) {
    return false;
  }
  // Espera a resposta ao watch antes de passar o socket a não bloqueante; eventos que cheguem junto ficam no codec.
  const auto deadline = std::chrono::steady_clock::now() + compositors::kIpcRequestTimeout;
  bool acknowledged = false;
  while (!acknowledged) {
    while (auto frame = m_watchCodec.next()) {
      const auto parsed = nlohmann::json::parse(*frame, nullptr, false);
      if (parsed.is_object() && (parsed.contains("result") || parsed.contains("error"))) {
        acknowledged = parsed.value("result", std::string{}) == "ok";
        if (!acknowledged) {
          return false;
        }
        break;
      }
    }
    if (!acknowledged && !readInto(m_watchFd, m_watchCodec, deadline)) {
      return false;
    }
  }
  const int flags = ::fcntl(m_watchFd, F_GETFL, 0);
  return flags >= 0 && ::fcntl(m_watchFd, F_SETFL, flags | O_NONBLOCK) == 0;
}

void WayfireWorkspaceBackend::cleanup() {
  if (m_queryFd >= 0) {
    ::close(m_queryFd);
    m_queryFd = -1;
  }
  if (m_watchFd >= 0) {
    ::close(m_watchFd);
    m_watchFd = -1;
  }
  m_watchCodec.clear();
}

std::optional<nlohmann::json> WayfireWorkspaceBackend::request(const nlohmann::json& message) {
  if (m_queryFd < 0) {
    return std::nullopt;
  }
  if (!compositors::sendAll(m_queryFd, compositors::wayfire::WayfireFrameCodec::encode(message.dump()))) {
    return std::nullopt;
  }
  // Um codec por pedido: esta conexão só recebe respostas, nunca eventos.
  compositors::wayfire::WayfireFrameCodec codec;
  const auto deadline = std::chrono::steady_clock::now() + compositors::kIpcRequestTimeout;
  while (true) {
    if (auto frame = codec.next()) {
      auto parsed = nlohmann::json::parse(*frame, nullptr, false);
      if (parsed.is_discarded()) {
        return std::nullopt;
      }
      return parsed;
    }
    if (!readInto(m_queryFd, codec, deadline)) {
      // Resposta perdida ou atrasada: a conexão deixa de ser confiável (a próxima resposta viria trocada).
      ::close(m_queryFd);
      m_queryFd = -1;
      return std::nullopt;
    }
  }
}

bool WayfireWorkspaceBackend::refresh() {
  const auto outputs = request({{"method", "window-rules/list-outputs"}});
  const auto views = request({{"method", "window-rules/list-views"}});
  if (!outputs.has_value() || !views.has_value()) {
    return false;
  }
  return m_state.applyOutputs(*outputs) && m_state.applyViews(*views);
}

bool WayfireWorkspaceBackend::applySnapshot(std::string_view outputsJson, std::string_view viewsJson) {
  const auto outputs = nlohmann::json::parse(outputsJson, nullptr, false);
  const auto views = nlohmann::json::parse(viewsJson, nullptr, false);
  return m_state.applyOutputs(outputs) && m_state.applyViews(views);
}

bool WayfireWorkspaceBackend::handleEventFrame(std::string_view json) {
  const auto event = nlohmann::json::parse(json, nullptr, false);
  if (!event.is_object()) {
    return false;
  }
  const auto name = event.find("event");
  if (name == event.end() || !name->is_string()
      || !compositors::wayfire::WayfireWorkspaceState::isRelevantEvent(name->get<std::string>())) {
    return false;
  }
  return m_state.eventChangesPlacement(event);
}

std::string WayfireWorkspaceBackend::signature() const {
  std::string out;
  for (const auto& ws : m_state.all()) {
    out += ws.name + (ws.active ? "A" : "a") + (ws.occupied ? "O" : "o") + ';';
  }
  for (const auto& window : m_state.workspaceWindows({})) {
    out += window.windowId + '|' + window.workspaceKey + '|' + window.appId + '|' + window.title + ';';
  }
  return out;
}

void WayfireWorkspaceBackend::notifyIfChanged() {
  std::string current = signature();
  if (current == m_lastSignature) {
    return;
  }
  m_lastSignature = std::move(current);
  if (m_changeCallback) {
    m_changeCallback();
  }
}

void WayfireWorkspaceBackend::dispatchPoll(short revents) {
  if (m_watchFd < 0) {
    return;
  }
  bool dirty = false;
  if ((revents & POLLIN) != 0) {
    char buffer[4096];
    while (true) {
      const ssize_t n = ::recv(m_watchFd, buffer, sizeof(buffer), 0);
      if (n < 0 && errno == EINTR) {
        continue;
      }
      if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
        break;
      }
      if (n <= 0 || !m_watchCodec.feed(std::string_view(buffer, static_cast<std::size_t>(n)))) {
        revents |= POLLHUP;
        break;
      }
    }
    // Uma releitura por rajada de eventos, não uma por evento.
    while (auto frame = m_watchCodec.next()) {
      dirty = handleEventFrame(*frame) || dirty;
    }
  }
  if (dirty && !refresh()) {
    kLog.warn("wayfire IPC query failed; dropping the connection");
    revents |= POLLHUP;
  }
  if ((revents & (POLLERR | POLLHUP | POLLNVAL)) != 0) {
    kLog.warn("wayfire IPC disconnected");
    cleanup();
  }
  notifyIfChanged();
}

std::string WayfireWorkspaceBackend::outputName(wl_output* output) const {
  return m_outputNameResolver != nullptr ? m_outputNameResolver(output) : std::string{};
}

std::vector<Workspace> WayfireWorkspaceBackend::forOutput(wl_output* output) const {
  const std::string name = outputName(output);
  return name.empty() ? std::vector<Workspace>{} : m_state.forOutput(name);
}

std::unordered_map<std::string, std::vector<std::string>>
WayfireWorkspaceBackend::appIdsByWorkspace(wl_output* output) const {
  const std::string name = outputName(output);
  if (output != nullptr && name.empty()) {
    return {};
  }
  return m_state.appIdsByWorkspace(name);
}

std::vector<WorkspaceWindow> WayfireWorkspaceBackend::workspaceWindows(wl_output* output) const {
  const std::string name = outputName(output);
  if (output != nullptr && name.empty()) {
    return {};
  }
  return m_state.workspaceWindows(name);
}

void WayfireWorkspaceBackend::activateOnOutput(const std::string& outputName, const std::string& workspaceName) {
  const auto id = m_state.outputId(outputName);
  const auto coordinates = m_state.coordinatesOf(outputName, workspaceName);
  if (!id.has_value() || !coordinates.has_value()) {
    return;
  }
  const auto reply = request(
      {{"method", "vswitch/set-workspace"},
       {"data", {{"x", coordinates->first}, {"y", coordinates->second}, {"output-id", *id}}}}
  );
  if (!reply.has_value() || reply->value("result", std::string{}) != "ok") {
    kLog.warn("vswitch/set-workspace {} on {} failed", workspaceName, outputName);
  }
  // O estado novo chega pelo evento wset-workspace-changed.
}

void WayfireWorkspaceBackend::activate(const std::string& id) {
  if (id.empty() || !isAvailable()) {
    return;
  }
  // Sem saída informada, vale a que está com o foco.
  std::string target;
  if (const auto focused = request({{"method", "window-rules/get-focused-output"}}); focused.has_value()) {
    if (const auto info = focused->find("info"); info != focused->end() && info->is_object()) {
      target = info->value("name", std::string{});
    }
  }
  if (target.empty()) {
    target = m_state.firstOutputName().value_or(std::string{});
  }
  activateOnOutput(target, id);
}

void WayfireWorkspaceBackend::activateForOutput(wl_output* output, const std::string& id) {
  const std::string name = outputName(output);
  if (name.empty()) {
    activate(id);
    return;
  }
  activateOnOutput(name, id);
}

void WayfireWorkspaceBackend::activateForOutput(wl_output* output, const Workspace& workspace) {
  activateForOutput(output, workspace.id.empty() ? workspace.name : workspace.id);
}
