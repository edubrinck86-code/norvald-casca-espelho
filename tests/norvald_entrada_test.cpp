// 22/12/2026: a entrada nova (greetd) contra um greetd de mentira num socket. Se isto quebrar, a pessoa fica de fora.
#include "shell/entrada/campo_senha.h"
#include "shell/entrada/fluxo_entrada.h"
#include "shell/entrada/sessoes_entrada.h"
#include "shell/entrada/recado_entrada.h"
#include "shell/entrada/sinais_maquina.h"
#include "shell/entrada/texto_entrada.h"
#include "shell/entrada/usuarios_entrada.h"
#include "tests/test_check.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <nlohmann/json.hpp>
#include <optional>
#include <sodium.h>
#include <string>
#include <sys/socket.h>
#include <sys/un.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace {
  using namespace norvald::entrada;
  using Estado = ResultadoEntrada::Estado;
  using json = nlohmann::json;

  std::filesystem::path g_pasta;

  bool lerTudo(int fd, char* d, std::size_t n) {
    while (n > 0) {
      const ssize_t r = ::recv(fd, d, n, 0);
      if (r <= 0) {
        return false;
      }
      d += r;
      n -= static_cast<std::size_t>(r);
    }
    return true;
  }

  void enviarCru(int fd, std::uint32_t tamanho, const std::string& corpo) {
    (void)::send(fd, &tamanho, sizeof(tamanho), MSG_NOSIGNAL);
    (void)::send(fd, corpo.data(), corpo.size(), MSG_NOSIGNAL);
  }

  void enviar(int fd, const json& j) {
    const std::string s = j.dump();
    enviarCru(fd, static_cast<std::uint32_t>(s.size()), s);
  }

  std::optional<json> receber(int fd) {
    std::uint32_t n = 0;
    if (!lerTudo(fd, reinterpret_cast<char*>(&n), sizeof(n)) || n > 65536) {
      return std::nullopt;
    }
    std::string s(n, '\0');
    if (!lerTudo(fd, s.data(), n)) {
      return std::nullopt;
    }
    return json::parse(s);
  }

  // um greetd de mentira: aceita uma conexão e deixa o roteiro conversar
  struct GreetdDeMentira {
    std::string caminho;
    int fd = -1;
    std::jthread linha;
    std::vector<json> pedidos;

    explicit GreetdDeMentira(const std::function<void(GreetdDeMentira&, int)>& roteiro) {
      static int n = 0;
      caminho = (g_pasta / ("s" + std::to_string(++n))).string();
      fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
      sockaddr_un e{};
      e.sun_family = AF_UNIX;
      std::memcpy(e.sun_path, caminho.c_str(), caminho.size() + 1);
      TEST_CHECK(::bind(fd, reinterpret_cast<sockaddr*>(&e), sizeof(e)) == 0);
      TEST_CHECK(::listen(fd, 1) == 0);
      linha = std::jthread([this, roteiro] {
        const int c = ::accept(fd, nullptr, nullptr);
        if (c < 0) {
          return;
        }
        roteiro(*this, c);
        ::close(c);
      });
    }
    ~GreetdDeMentira() {
      ::shutdown(fd, SHUT_RDWR);
      linha.join();
      ::close(fd);
    }
    json pedido(int c) {
      auto j = receber(c);
      pedidos.push_back(j.value_or(json::object()));
      return pedidos.back();
    }
    void juntar() { linha.join(); linha = std::jthread([] {}); }
  };

  json pergunta(const char* tipo, const char* texto) {
    return {{"type", "auth_message"}, {"auth_message_type", tipo}, {"auth_message", texto}};
  }
  const json kSucesso{{"type", "success"}};
  const json kErroSenha{{"type", "error"}, {"error_type", "auth_error"}, {"description", "pam: auth error"}};

  const Sessao kSessao{.id = "wayfire", .nome = "Wayfire", .comando = "wayfire", .desktops = "Wayfire:wlroots"};
  const std::string kSenha = "cha de \"maçã\" \\ 1\t"; // senha de teste, com tudo que o JSON escapa

  void senhaCerta() {
    GreetdDeMentira g([](GreetdDeMentira& s, int c) {
      s.pedido(c);
      enviar(c, pergunta("secret", "Password: "));
      s.pedido(c);
      enviar(c, kSucesso);
      s.pedido(c);
      enviar(c, kSucesso);
    });
    FluxoEntrada f(g.caminho, 5);
    const auto r = f.entrar("pessoa", kSenha, kSessao);
    g.juntar();
    TEST_CHECK(r.estado == Estado::Iniciada);
    TEST_CHECK(g.pedidos.size() == 3);
    TEST_CHECK(g.pedidos[0]["type"] == "create_session" && g.pedidos[0]["username"] == "pessoa");
    TEST_CHECK(g.pedidos[1]["type"] == "post_auth_message_response" && g.pedidos[1]["response"] == kSenha);
    TEST_CHECK(g.pedidos[2]["type"] == "start_session" && g.pedidos[2]["cmd"] == json::array({"wayfire"}));
    const auto env = g.pedidos[2]["env"].get<std::vector<std::string>>();
    TEST_CHECK(env == SessoesEntrada::ambiente(kSessao));
    TEST_CHECK(env.size() == 4 && env[0] == "XDG_SESSION_TYPE=wayland");
  }

  void senhaErrada() {
    GreetdDeMentira g([](GreetdDeMentira& s, int c) {
      s.pedido(c);
      enviar(c, pergunta("secret", "Password: "));
      s.pedido(c);
      enviar(c, kErroSenha);
      s.pedido(c);
      enviar(c, kSucesso);
    });
    FluxoEntrada f(g.caminho, 5);
    const auto r = f.entrar("pessoa", "errada", kSessao);
    g.juntar();
    TEST_CHECK(r.estado == Estado::SenhaErrada && r.mensagem == "Senha incorreta.");
    // sem cancelar, a tentativa seguinte seria recusada
    TEST_CHECK(g.pedidos.size() == 3 && g.pedidos[2]["type"] == "cancel_session");
  }

  void mensagemExtraDoPam() {
    GreetdDeMentira g([](GreetdDeMentira& s, int c) {
      s.pedido(c);
      enviar(c, pergunta("info", "A senha expira amanhã."));
      s.pedido(c);
      enviar(c, pergunta("secret", "Password: "));
      s.pedido(c);
      enviar(c, pergunta("error", "Aviso do PAM."));
      s.pedido(c);
      enviar(c, kErroSenha);
      s.pedido(c);
      enviar(c, kSucesso);
    });
    FluxoEntrada f(g.caminho, 5);
    const auto r = f.entrar("pessoa", "x", kSessao);
    g.juntar();
    TEST_CHECK(r.estado == Estado::SenhaErrada);
    TEST_CHECK(r.mensagem.find("expira") != std::string::npos && r.mensagem.find("Aviso do PAM") != std::string::npos);
    TEST_CHECK(g.pedidos[1]["response"].is_null() && g.pedidos[3]["response"].is_null());
  }

  void segundaPergunta() {
    GreetdDeMentira g([](GreetdDeMentira& s, int c) {
      s.pedido(c);
      // pergunta que ecoa antes da senha: a senha NÃO pode ir nela
      enviar(c, pergunta("visible", "Código:"));
      s.pedido(c);
      enviar(c, kSucesso);
      s.pedido(c);
      enviar(c, kSucesso);
    });
    FluxoEntrada f(g.caminho, 5);
    const auto r = f.entrar("pessoa", "segredo", kSessao);
    TEST_CHECK(r.estado == Estado::Pergunta && !r.secreta && r.mensagem == "Código:");
    const auto r2 = f.responder("123456", kSessao);
    g.juntar();
    TEST_CHECK(r2.estado == Estado::Iniciada);
    TEST_CHECK(g.pedidos[1]["response"] == "123456");
  }

  void greetdQueCai() {
    for (int depois = 0; depois < 3; ++depois) {
      GreetdDeMentira g([depois](GreetdDeMentira& s, int c) {
        s.pedido(c);
        if (depois == 0) {
          return;
        }
        enviar(c, pergunta("secret", "Password: "));
        s.pedido(c);
        if (depois == 1) {
          return;
        }
        enviar(c, kSucesso);
        s.pedido(c);
      });
      FluxoEntrada f(g.caminho, 5);
      const auto r = f.entrar("pessoa", "x", kSessao);
      TEST_CHECK(r.estado == Estado::Falha && !r.mensagem.empty());
    }
    FluxoEntrada semServico((g_pasta / "nada").string(), 1);
    TEST_CHECK(semServico.entrar("pessoa", "x", kSessao).estado == Estado::Falha);
  }

  void respostaQuebrada() {
    const std::vector<std::function<void(int)>> quebras{
        [](int c) { enviarCru(c, 9, "não é js!"); },
        [](int c) { enviarCru(c, 0, ""); },
        [](int c) { enviarCru(c, 0xFFFFFFFF, "{}"); },
        [](int c) { enviarCru(c, 500, "{\"type\":"); },
        [](int c) { enviar(c, {{"type", "surpresa"}}); },
        [](int c) { enviar(c, {{"type", 7}}); },
        [](int c) { enviar(c, {{"type", "auth_message"}, {"auth_message_type", "???"}}); },
        [](int c) { enviar(c, json::array()); },
    };
    for (const auto& quebra : quebras) {
      GreetdDeMentira g([&quebra](GreetdDeMentira& s, int c) {
        s.pedido(c);
        quebra(c);
      });
      FluxoEntrada f(g.caminho, 2);
      TEST_CHECK(f.entrar("pessoa", "x", kSessao).estado == Estado::Falha);
    }
  }

  void sessaoRecusada() {
    GreetdDeMentira g([](GreetdDeMentira& s, int c) {
      s.pedido(c);
      enviar(c, kSucesso);
      s.pedido(c);
      enviar(c, {{"type", "error"}, {"error_type", "error"}, {"description", "comando ruim"}});
      s.pedido(c);
      enviar(c, kSucesso);
    });
    FluxoEntrada f(g.caminho, 5);
    const auto r = f.entrar("pessoa", "x", kSessao);
    g.juntar();
    TEST_CHECK(r.estado == Estado::Falha && r.mensagem.find("comando ruim") != std::string::npos);
    TEST_CHECK(g.pedidos.back()["type"] == "cancel_session");
  }

  void campo() {
    CampoSenha c;
    for (const std::uint32_t u : {0x61U, 0xE7U, 0x20ACU, 0x1F511U}) {
      c.acrescentar(u);
    }
    c.acrescentar('\n');
    c.acrescentar(0x7F);
    TEST_CHECK(c.texto() == "aç€🔑" && c.caracteres() == 4);
    c.apagar();
    c.apagar();
    TEST_CHECK(c.texto() == "aç");
    c.limpar();
    c.apagar();
    TEST_CHECK(c.vazio());
    for (int i = 0; i < 600; ++i) {
      c.acrescentar(0xE7);
    }
    TEST_CHECK(c.texto().size() == CampoSenha::kCapacidade);
  }

  void listas() {
    const auto a = g_pasta / "a";
    const auto b = g_pasta / "b";
    std::filesystem::create_directories(a);
    std::filesystem::create_directories(b);
    std::ofstream(a / "wayfire.desktop") << "[Desktop Entry]\nName=Wayfire\nExec=/bin/sh %U\nDesktopNames=Wayfire;wlroots;\n";
    std::ofstream(b / "wayfire.desktop") << "[Desktop Entry]\nName=Outro\nExec=outro\n";
    std::ofstream(b / "gnome.desktop") << "[Desktop Entry]\nName=GNOME\nExec=gnome-session\n[X]\nName=nao\n";
    std::ofstream(b / "falta.desktop") << "[Desktop Entry]\nName=F\nExec=f\nTryExec=/nao/existe\n";
    std::ofstream(b / "oculta.desktop") << "[Desktop Entry]\nName=O\nExec=o\nHidden=true\n";
    const auto s = SessoesEntrada::listar({a, b, g_pasta / "inexistente"});
    TEST_CHECK(s.size() == 2);
    TEST_CHECK(s[0].id == "wayfire" && s[0].comando == "/bin/sh" && s[0].desktops == "Wayfire:wlroots");
    TEST_CHECK(s[1].id == "gnome" && s[1].nome == "GNOME");
    TEST_CHECK(SessoesEntrada::preferida(s, "gnome") == 1 && SessoesEntrada::preferida(s, "nada") == 0);

    std::ofstream(g_pasta / "passwd") << "root:x:0:0:root:/root:/bin/bash\n"
                                         "pessoa:x:1000:1000:Pessoa,,,:/home/pessoa:/bin/bash\n"
                                         "servico:x:1001:1001::/var:/usr/sbin/nologin\n"
                                         "outra:x:1002:1002::/home/outra:/bin/sh\n"
                                         "nobody:x:65534:65534::/:/usr/sbin/nologin\nlixo\n";
    const auto u = UsuariosEntrada::listar(g_pasta / "passwd");
    TEST_CHECK(u.size() == 2 && u[0].login == "pessoa" && u[0].nome == "Pessoa" && u[1].nome == "outra");
  }

  void textos() {
    std::tm tm{};
    tm.tm_mday = 24;
    tm.tm_mon = 11;
    tm.tm_wday = 4;
    TEST_CHECK(texto::dataCurta(tm) == "qui, 24 de dez");
    TEST_CHECK(texto::inicial("pessoa") == "P" && texto::inicial("érica") == "É" && texto::inicial("").empty());
    TEST_CHECK(texto::fim("aç€🔑", 2) == "€🔑" && texto::fim("aç", 9) == "aç" && texto::fim("", 3).empty());
  }

  void sinais() {
    const auto classe = g_pasta / "class";
    TEST_CHECK(SinaisMaquina::ler(classe) == SinaisMaquina{});
    auto fonte = [&](const char* nome, const char* escopo, int carga) {
      const auto p = classe / "power_supply" / nome;
      std::filesystem::create_directories(p);
      std::ofstream(p / "type") << "Battery\n";
      std::ofstream(p / "scope") << escopo << "\n";
      std::ofstream(p / "capacity") << carga << "\n";
      std::ofstream(p / "status") << "Charging\n";
    };
    fonte("mouse", "Device", 12);
    TEST_CHECK(!SinaisMaquina::ler(classe).bateria);
    fonte("BAT0", "System", 83);
    std::filesystem::create_directories(classe / "net" / "sem_fio" / "wireless");
    std::filesystem::create_directories(classe / "net" / "cabo");
    std::ofstream(classe / "net" / "cabo" / "operstate") << "up\n";
    std::ofstream(classe / "net" / "sem_fio" / "operstate") << "down\n";
    auto s = SinaisMaquina::ler(classe);
    TEST_CHECK(s.bateria == 83.0 && s.carregando && s.wifi == false);
    std::ofstream(classe / "net" / "sem_fio" / "operstate") << "up\n";
    TEST_CHECK(SinaisMaquina::ler(classe).wifi == true);
  }

  void recado() {
    const auto pasta = g_pasta / "recado";
    const auto papel = g_pasta / "papel.png";
    RecadoEntrada r{.claro = true, .surfaceTint = "#0e1613", .accent = "#a6aebf,#d6d9e1", .fundo = papel.string()};
    std::ofstream(papel) << "imagem";
    TEST_CHECK(!RecadoEntrada::gravar(pasta, r)); // sem a pasta do instalador, não inventa outra
    std::filesystem::create_directories(pasta);
    TEST_CHECK(!RecadoEntrada::ler(pasta));
    TEST_CHECK(RecadoEntrada::gravar(pasta, r));
    auto lido = RecadoEntrada::ler(pasta);
    TEST_CHECK(lido && lido->claro && lido->surfaceTint == r.surfaceTint && lido->accent == r.accent);
    TEST_CHECK(lido->fundo == (pasta / "fundo").string());
    r.claro = false;
    std::ofstream(papel) << "outra imagem";
    TEST_CHECK(RecadoEntrada::gravar(pasta, r));
    lido = RecadoEntrada::ler(pasta);
    TEST_CHECK(lido && !lido->claro && std::filesystem::file_size(lido->fundo) == 12);
    r.accent = "x\nmodo=claro"; // quebra de linha não vira outra chave
    TEST_CHECK(!RecadoEntrada::gravar(pasta, r) && !RecadoEntrada::ler(pasta)->claro);
    std::ofstream(pasta / "aparencia.ini") << "lixo";
    TEST_CHECK(!RecadoEntrada::ler(pasta));
  }

  // 24/12/2026: um cavaleiro por tema
  void fundoPorTema() {
    const auto pasta = g_pasta / "papeis";
    std::filesystem::create_directories(pasta);
    for (const char* nome : {"par.jpg", "par-escuro.jpg", "so.jpg", "so2-escuro.jpg"}) {
      std::ofstream(pasta / nome) << "x";
    }
    const auto em = [&](const char* nome) { return (pasta / nome).string(); };
    TEST_CHECK(RecadoEntrada::fundoDoModo(em("par.jpg"), true) == em("par.jpg"));
    TEST_CHECK(RecadoEntrada::fundoDoModo(em("par.jpg"), false) == em("par-escuro.jpg"));
    TEST_CHECK(RecadoEntrada::fundoDoModo(em("par-escuro.jpg"), true) == em("par.jpg"));
    TEST_CHECK(RecadoEntrada::fundoDoModo(em("par-escuro.jpg"), false) == em("par-escuro.jpg"));
    TEST_CHECK(RecadoEntrada::fundoDoModo(em("so.jpg"), false) == em("so.jpg"));
    TEST_CHECK(RecadoEntrada::fundoDoModo(em("so2-escuro.jpg"), true) == em("so2-escuro.jpg"));
    TEST_CHECK(RecadoEntrada::fundoDoModo("", false).empty());
  }
} // namespace

int main() {
  TEST_CHECK(sodium_init() >= 0);
  char modelo[] = "/tmp/entrada.XXXXXX";
  TEST_CHECK(::mkdtemp(modelo) != nullptr);
  g_pasta = modelo;
  senhaCerta();
  senhaErrada();
  mensagemExtraDoPam();
  segundaPergunta();
  greetdQueCai();
  respostaQuebrada();
  sessaoRecusada();
  campo();
  listas();
  textos();
  sinais();
  recado();
  fundoPorTema();
  std::filesystem::remove_all(g_pasta);
}
