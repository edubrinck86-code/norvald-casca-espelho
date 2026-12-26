#include "compositors/unix_socket.h"
#include "compositors/wayfire/wayfire_frame_codec.h"
#include "compositors/wayfire/wayfire_workspace_backend.h"
#include "tests/test_check.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <thread>
#include <unistd.h>
#include <vector>

using compositors::wayfire::WayfireFrameCodec;
using nlohmann::json;

namespace {

  // Wayfire de mentira: fala o mesmo protocolo (moldura + JSON) num socket de verdade, para testar a ponte
  // inteira sem compositor. Guarda o último set-workspace recebido.
  class FakeWayfire {
  public:
    explicit FakeWayfire(const std::string& path) {
      m_listen = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
      sockaddr_un addr{};
      addr.sun_family = AF_UNIX;
      std::snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", path.c_str());
      ::unlink(path.c_str());
      TEST_CHECK(::bind(m_listen, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0);
      TEST_CHECK(::listen(m_listen, 8) == 0);
      m_thread = std::thread([this] { run(); });
    }

    ~FakeWayfire() {
      m_stop = true;
      m_thread.join();
      for (const auto& c : m_clients) {
        ::close(c.fd);
      }
      ::close(m_listen);
    }

    std::atomic<int> setWorkspaceX{-1};
    std::atomic<int> setWorkspaceOutput{-1};
    std::atomic<bool> dropWatchers{false};

  private:
    struct Client {
      int fd = -1;
      WayfireFrameCodec codec;
      bool watching = false;
    };

    static json outputsJson(int current) {
      return json::array({json{
          {"id", 3},
          {"name", "HDMI-A-2"},
          {"geometry", {{"x", 0}, {"y", 0}, {"width", 1920}, {"height", 1080}}},
          {"workspace", {{"grid_width", 4}, {"grid_height", 1}, {"x", current}, {"y", 0}}},
      }});
    }

    json viewsJson() const {
      json views = json::array();
      for (int i = 0; i < m_views; ++i) {
        views.push_back(
            {{"id", 20 + i},
             {"app-id", "foot"},
             {"title", "foot"},
             {"type", "toplevel"},
             {"mapped", true},
             {"output-name", "HDMI-A-2"},
             {"minimized", false},
             {"sticky", false},
             {"geometry", {{"x", 100 + (i * 1920)}, {"y", 100}, {"width", 400}, {"height", 300}}}}
        );
      }
      return views;
    }

    void send(int fd, const json& message) { (void)compositors::sendAll(fd, WayfireFrameCodec::encode(message.dump())); }

    void broadcast(const json& event) {
      for (auto& c : m_clients) {
        if (c.watching) {
          send(c.fd, event);
        }
      }
    }

    void handle(Client& client, const json& request) {
      const std::string method = request.value("method", std::string{});
      if (method == "window-rules/list-outputs") {
        send(client.fd, outputsJson(m_current));
      } else if (method == "window-rules/list-views") {
        send(client.fd, viewsJson());
      } else if (method == "window-rules/get-focused-output") {
        send(client.fd, json{{"info", outputsJson(m_current)[0]}, {"result", "ok"}});
      } else if (method == "window-rules/events/watch") {
        client.watching = true;
        send(client.fd, json{{"result", "ok"}});
      } else if (method == "vswitch/set-workspace") {
        setWorkspaceX = request["data"]["x"].get<int>();
        setWorkspaceOutput = request["data"]["output-id"].get<int>();
        m_current = setWorkspaceX;
        send(client.fd, json{{"result", "ok"}});
        broadcast(json{{"event", "wset-workspace-changed"}});
      } else if (method == "test/map-view") {
        ++m_views;
        send(client.fd, json{{"result", "ok"}});
        broadcast(json{{"event", "view-mapped"}});
      } else if (method == "test/title") {
        send(client.fd, json{{"result", "ok"}});
        broadcast(json{{"event", "view-title-changed"}});
      } else {
        send(client.fd, json{{"error", "No such method found!"}});
      }
    }

    void run() {
      while (!m_stop) {
        std::vector<pollfd> fds{{m_listen, POLLIN, 0}};
        for (const auto& c : m_clients) {
          fds.push_back({c.fd, POLLIN, 0});
        }
        if (::poll(fds.data(), fds.size(), 20) <= 0) {
          if (dropWatchers) {
            dropAll();
          }
          continue;
        }
        if ((fds[0].revents & POLLIN) != 0) {
          m_clients.push_back(Client{.fd = ::accept4(m_listen, nullptr, nullptr, SOCK_CLOEXEC)});
        }
        for (std::size_t i = 0; i + 1 < fds.size() && i < m_clients.size(); ++i) {
          if ((fds[i + 1].revents & POLLIN) == 0) {
            continue;
          }
          char buffer[4096];
          const ssize_t n = ::recv(m_clients[i].fd, buffer, sizeof(buffer), 0);
          if (n <= 0) {
            ::close(m_clients[i].fd);
            m_clients[i].fd = -1;
            continue;
          }
          (void)m_clients[i].codec.feed(std::string_view(buffer, static_cast<std::size_t>(n)));
          while (auto frame = m_clients[i].codec.next()) {
            handle(m_clients[i], json::parse(*frame));
          }
        }
        std::erase_if(m_clients, [](const Client& c) { return c.fd < 0; });
        if (dropWatchers) {
          dropAll();
        }
      }
    }

    void dropAll() {
      for (auto& c : m_clients) {
        if (c.watching) {
          ::shutdown(c.fd, SHUT_RDWR);
        }
      }
      dropWatchers = false;
    }

    int m_listen = -1;
    int m_current = 0;
    int m_views = 1;
    std::atomic<bool> m_stop{false};
    std::vector<Client> m_clients;
    std::thread m_thread;
  };

  // Faz um pedido do teste ao Wayfire de mentira (dispara eventos no watch da ponte).
  void poke(const std::string& path, const char* method) {
    const int fd = compositors::connectUnixSocket(path, 0, std::chrono::milliseconds(500));
    TEST_CHECK(fd >= 0);
    TEST_CHECK(compositors::sendAll(fd, WayfireFrameCodec::encode(json{{"method", method}}.dump())));
    char buffer[256];
    (void)::recv(fd, buffer, sizeof(buffer), 0);
    ::close(fd);
  }

  bool waitReadable(int fd) {
    pollfd p{fd, POLLIN, 0};
    return ::poll(&p, 1, 2000) > 0;
  }

} // namespace

int main() {
  WayfireWorkspaceBackend plain;
  // Sem WAYFIRE_SOCKET a ponte não liga (nunca entra em outro compositor).
  ::unsetenv("WAYFIRE_SOCKET");
  TEST_CHECK(!plain.connectSocket());
  TEST_CHECK(!plain.isAvailable());

  // Alimentação direta (sem socket): mesmo caminho do snapshot.
  TEST_CHECK(plain.applySnapshot(
      R"([{"id":1,"name":"eDP-1","geometry":{"x":0,"y":0,"width":2560,"height":1600},)"
      R"("workspace":{"grid_width":2,"grid_height":1,"x":1,"y":0}}])",
      "[]"
  ));
  TEST_CHECK(plain.all().size() == 2 && plain.all()[1].active);
  TEST_CHECK(!plain.applySnapshot("not json", "[]"));
  TEST_CHECK(plain.handleEventFrame(R"({"event":"view-mapped"})"));
  TEST_CHECK(!plain.handleEventFrame(R"({"event":"view-focused"})"));
  TEST_CHECK(!plain.handleEventFrame("lixo"));
  TEST_CHECK(!plain.handleEventFrame(R"({"result":"ok"})"));

  const auto path = (std::filesystem::temp_directory_path() / ("wf-test-" + std::to_string(::getpid()) + ".sock")).string();
  ::setenv("WAYFIRE_SOCKET", path.c_str(), 1);
  auto* const fakeOutput = reinterpret_cast<wl_output*>(0x1);

  {
    WayfireWorkspaceBackend backend;
    backend.setOutputNameResolver([](wl_output*) { return std::string("HDMI-A-2"); });
    int changes = 0;
    backend.setChangeCallback([&] { ++changes; });
    // Servidor ainda não existe: falha limpa, sem travar.
    TEST_CHECK(!backend.connectSocket());

    FakeWayfire server(path);
    TEST_CHECK(backend.connectSocket());
    TEST_CHECK(backend.isAvailable() && backend.pollFd() >= 0);
    auto ws = backend.forOutput(fakeOutput);
    TEST_CHECK(ws.size() == 4 && ws[0].active && ws[0].occupied && !ws[1].occupied);

    // Trocar de espaço: o comando sai com x/y/output-id certos e o estado novo vem pelo evento.
    backend.activateForOutput(fakeOutput, ws[2]);
    TEST_CHECK(server.setWorkspaceX == 2 && server.setWorkspaceOutput == 3);
    TEST_CHECK(waitReadable(backend.pollFd()));
    backend.dispatchPoll(POLLIN);
    ws = backend.forOutput(fakeOutput);
    TEST_CHECK(ws[2].active && !ws[0].active);
    TEST_CHECK(changes == 1);

    // Janela nova (evento view-mapped) muda a ocupação: a vista agora está no espaço 3, a nova janela cai no 4.
    poke(path, "test/map-view");
    TEST_CHECK(waitReadable(backend.pollFd()));
    backend.dispatchPoll(POLLIN);
    TEST_CHECK(backend.forOutput(fakeOutput)[3].occupied);
    TEST_CHECK(changes == 2);

    // Evento que não interessa não relê nem avisa.
    poke(path, "test/title");
    TEST_CHECK(waitReadable(backend.pollFd()));
    backend.dispatchPoll(POLLIN);
    TEST_CHECK(changes == 2);

    // Espaço que não existe é ignorado sem mandar nada.
    server.setWorkspaceX = -1;
    backend.activateForOutput(fakeOutput, std::string("9"));
    TEST_CHECK(server.setWorkspaceX == -1);

    // Compositor derruba o watch: a ponte se declara indisponível em vez de ficar com estado velho.
    server.dropWatchers = true;
    TEST_CHECK(waitReadable(backend.pollFd()));
    backend.dispatchPoll(POLLIN | POLLHUP);
    TEST_CHECK(!backend.isAvailable());
  }

  // Opcional: contra o Wayfire de verdade, só leitura. NORVALD_WAYFIRE_LIVE=1 com o socket da sessão.
  if (const char* live = std::getenv("NORVALD_WAYFIRE_LIVE_SOCKET"); live != nullptr && live[0] != '\0') {
    ::setenv("WAYFIRE_SOCKET", live, 1);
    WayfireWorkspaceBackend backend;
    TEST_CHECK(backend.connectSocket());
    for (const auto& w : backend.all()) {
      std::println("live ws {} active={} occupied={}", w.name, w.active, w.occupied);
    }
  }
  ::unlink(path.c_str());
  return 0;
}
