// Norvald OS: a base dos apps separados da casca (27/12/2026), sem tela e sem rede. Roda num barramento só do teste.

#include "apps/canal_app.h"
#include "apps/espera_porta.h"
#include "apps/fontes_laco.h"
#include "config/config_service.h"
#include "core/poll_source.h"
#include "dbus/session_bus.h"
#include "test_check.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <unistd.h>

using namespace norvald::apps;
namespace fs = std::filesystem;

namespace {
  struct FonteFalsa final : PollSource {
    int prazo = -1;
    int fd = -1;
    int chamadas = 0;
    int pollTimeoutMs() const override { return prazo; }
    void dispatch(const std::vector<pollfd>& /*fds*/, std::size_t /*inicio*/) override { ++chamadas; }
    void doAddPollFds(std::vector<pollfd>& fds) override {
      if (fd >= 0) fds.push_back({.fd = fd, .events = POLLIN, .revents = 0});
    }
  };

  int volta(FontesDoLaco& laco, const std::vector<PollSource*>& fontes, int no_maximo) {
    std::vector<pollfd> fds{{.fd = -1, .events = POLLIN, .revents = 0}};
    const int t = laco.preparar(fontes, fds);
    (void)::poll(fds.data(), fds.size(), t < 0 ? no_maximo : std::min(t, no_maximo));
    laco.despachar(fds);
    return t;
  }

  void prazoNaoEAdiado() {
    FontesDoLaco laco;
    FonteFalsa relogio; // responde sempre "daqui a 40 ms", como quem conta de agora
    relogio.prazo = 40;
    FonteFalsa barulho; // acorda a cada 5 ms
    barulho.prazo = 5;
    for (int i = 0; i < 40 && relogio.chamadas == 0; ++i) (void)volta(laco, {&relogio, &barulho}, 5);
    TEST_CHECK(relogio.chamadas == 1);
    TEST_CHECK(barulho.chamadas >= 4);
  }

  void soQuemRecebeu() {
    int cano[2];
    TEST_CHECK(::pipe(cano) == 0);
    FontesDoLaco laco;
    FonteFalsa quieta;
    FonteFalsa avisada;
    avisada.fd = cano[0];
    TEST_CHECK(volta(laco, {&quieta, &avisada}, 1) == -1);
    TEST_CHECK(avisada.chamadas == 0);
    TEST_CHECK(::write(cano[1], "x", 1) == 1);
    (void)volta(laco, {&quieta, &avisada}, 100);
    TEST_CHECK(avisada.chamadas == 1 && quieta.chamadas == 0);
    ::close(cano[0]);
    ::close(cano[1]);
  }

  void esperaSoltaTudoUmaVez() {
    EsperaPorta espera;
    std::string ordem;
    espera.juntar([&] { ordem += "a"; });
    espera.juntar([&] { ordem += "b"; });
    espera.soltar();
    espera.soltar();
    TEST_CHECK(ordem == "ab" && espera.vazia());
  }

  void estadoFicaNaPastaDoApp(const fs::path& casa) {
    const fs::path app = casa / "estado-do-app";
    ConfigService config(app);
    TEST_CHECK(config.setStateString("norvald_agenda", "escondidas", "[\"x\"]"));
    TEST_CHECK(fs::exists(app / "state.toml"));
    TEST_CHECK(!fs::exists(casa / ".local/state/noctalia/state.toml"));
    // o ajuste continua vindo da casca
    TEST_CHECK(config.config().accessibility.uiScale == 1.25F);
  }

  void umaCopiaSo() {
    const FichaApp ficha{.id = "norvald-teste", .barramento = "br.com.norvald.Teste", .titulo = "Teste"};
    TEST_CHECK(!CanalApp::pedirParaAbrir(ficha, {}));

    SessionBus barramento;
    CanalApp canal(ficha, barramento);
    std::string pedido;
    TEST_CHECK(canal.assumir({
        .abrir = [&](const CanalApp::Opcoes& o) { pedido = o.at("pedido"); },
        .porta = [](const std::string& p, std::function<void(std::string)> r) { r("eco:" + p); },
    }));
    SessionBus outro;
    CanalApp segundo(ficha, outro);
    TEST_CHECK(!segundo.assumir({}));

    std::atomic<bool> fim{false};
    bool abriu = false;
    std::optional<std::string> resposta;
    std::thread cliente([&] {
      abriu = CanalApp::pedirParaAbrir(ficha, {{"pedido", "2027-01-02"}});
      resposta = CanalApp::pedirPorta(ficha, "oi");
      fim = true;
    });
    const auto ate = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!fim && std::chrono::steady_clock::now() < ate) {
      barramento.processPendingEvents();
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    cliente.join();
    TEST_CHECK(abriu && pedido == "2027-01-02");
    TEST_CHECK(resposta == "eco:oi");
  }
} // namespace

int main() {
  std::string modelo = (fs::temp_directory_path() / "norvald-apps.XXXXXX").string();
  TEST_CHECK(::mkdtemp(modelo.data()) != nullptr);
  const fs::path casa = modelo;
  fs::create_directories(casa / ".config/noctalia");
  std::ofstream(casa / ".config/noctalia/config.toml") << "[accessibility]\nui_scale = 1.25\n";
  ::setenv("HOME", casa.c_str(), 1);
  for (const char* v : {"XDG_CONFIG_HOME", "XDG_STATE_HOME", "NOCTALIA_CONFIG_HOME", "NOCTALIA_STATE_HOME"}) ::unsetenv(v);

  prazoNaoEAdiado();
  soQuemRecebeu();
  esperaSoltaTudoUmaVez();
  estadoFicaNaPastaDoApp(casa);
  umaCopiaSo();
  fs::remove_all(casa);
  return 0;
}
