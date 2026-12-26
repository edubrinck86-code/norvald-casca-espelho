#include "shell/entrada/greetd_cliente.h"

#include <array>
#include <cerrno>
#include <cstring>
#include <nlohmann/json.hpp>
#include <sodium.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <utility>

namespace norvald::entrada {

  namespace {
    constexpr std::uint32_t kMaiorResposta = 64 * 1024;

    // Escape JSON à mão: passar o segredo pelo nlohmann deixaria cópias na memória que ninguém zera.
    void escapar(std::vector<char>& saida, std::string_view texto) {
      static constexpr char kHex[] = "0123456789abcdef";
      for (const char c : texto) {
        const auto u = static_cast<unsigned char>(c);
        if (c == '"' || c == '\\') {
          saida.push_back('\\');
          saida.push_back(c);
        } else if (u < 0x20) {
          for (const char p : {'\\', 'u', '0', '0', kHex[u >> 4], kHex[u & 0xF]}) {
            saida.push_back(p);
          }
        } else {
          saida.push_back(c);
        }
      }
    }

    std::string campo(const nlohmann::json& j, const char* nome) {
      const auto it = j.find(nome);
      return it != j.end() && it->is_string() ? it->get<std::string>() : std::string();
    }
  } // namespace

  bool GreetdCliente::conectar(const std::string& caminho, int limiteSeg) {
    fechar();
    m_falha.clear();
    sockaddr_un endereco{};
    endereco.sun_family = AF_UNIX;
    if (caminho.empty() || caminho.size() >= sizeof(endereco.sun_path)) {
      m_falha = "GREETD_SOCK ausente ou longo demais";
      return false;
    }
    std::memcpy(endereco.sun_path, caminho.c_str(), caminho.size() + 1);
    m_fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (m_fd < 0) {
      m_falha = std::strerror(errno);
      return false;
    }
    const timeval limite{.tv_sec = limiteSeg, .tv_usec = 0};
    ::setsockopt(m_fd, SOL_SOCKET, SO_RCVTIMEO, &limite, sizeof(limite));
    ::setsockopt(m_fd, SOL_SOCKET, SO_SNDTIMEO, &limite, sizeof(limite));
    if (::connect(m_fd, reinterpret_cast<const sockaddr*>(&endereco), sizeof(endereco)) != 0) {
      m_falha = std::strerror(errno);
      fechar();
      return false;
    }
    return true;
  }

  void GreetdCliente::fechar() noexcept {
    if (m_fd >= 0) {
      ::close(m_fd);
      m_fd = -1;
    }
  }

  std::nullopt_t GreetdCliente::quebrou(std::string motivo) {
    m_falha = std::move(motivo);
    fechar();
    return std::nullopt;
  }

  bool GreetdCliente::escrever(const char* dados, std::size_t n) {
    while (n > 0) {
      const ssize_t escrito = ::send(m_fd, dados, n, MSG_NOSIGNAL);
      if (escrito < 0 && errno == EINTR) {
        continue;
      }
      if (escrito <= 0) {
        return false;
      }
      dados += escrito;
      n -= static_cast<std::size_t>(escrito);
    }
    return true;
  }

  bool GreetdCliente::ler(char* dados, std::size_t n) {
    while (n > 0) {
      const ssize_t lido = ::recv(m_fd, dados, n, 0);
      if (lido < 0 && errno == EINTR) {
        continue;
      }
      if (lido <= 0) {
        return false;
      }
      dados += lido;
      n -= static_cast<std::size_t>(lido);
    }
    return true;
  }

  std::optional<RespostaGreetd> GreetdCliente::trocar(std::string_view corpo) {
    if (m_fd < 0) {
      return quebrou("sem conexão com o greetd");
    }
    const auto tamanho = static_cast<std::uint32_t>(corpo.size());
    std::array<char, 4> prefixo{};
    std::memcpy(prefixo.data(), &tamanho, sizeof(tamanho));
    if (!escrever(prefixo.data(), prefixo.size()) || !escrever(corpo.data(), corpo.size())) {
      return quebrou("o greetd fechou a conexão");
    }
    if (!ler(prefixo.data(), prefixo.size())) {
      return quebrou("o greetd não respondeu");
    }
    std::uint32_t n = 0;
    std::memcpy(&n, prefixo.data(), sizeof(n));
    if (n == 0 || n > kMaiorResposta) {
      return quebrou("resposta do greetd com tamanho inválido");
    }
    std::string resposta(n, '\0');
    if (!ler(resposta.data(), n)) {
      return quebrou("resposta do greetd cortada");
    }
    const auto j = nlohmann::json::parse(resposta, nullptr, false);
    if (!j.is_object()) {
      return quebrou("resposta do greetd ilegível");
    }
    RespostaGreetd r;
    const std::string tipo = campo(j, "type");
    if (tipo == "success") {
      r.tipo = RespostaGreetd::Tipo::Sucesso;
    } else if (tipo == "error") {
      r.tipo = RespostaGreetd::Tipo::Erro;
      r.erroDeSenha = campo(j, "error_type") == "auth_error";
      r.texto = campo(j, "description");
    } else if (tipo == "auth_message") {
      r.tipo = RespostaGreetd::Tipo::Pergunta;
      r.texto = campo(j, "auth_message");
      const std::string pedido = campo(j, "auth_message_type");
      if (pedido == "secret") {
        r.pedido = RespostaGreetd::Pedido::Segredo;
      } else if (pedido == "visible") {
        r.pedido = RespostaGreetd::Pedido::Visivel;
      } else if (pedido == "info") {
        r.pedido = RespostaGreetd::Pedido::Info;
      } else if (pedido == "error") {
        r.pedido = RespostaGreetd::Pedido::Aviso;
      } else {
        return quebrou("pergunta do greetd de tipo desconhecido");
      }
    } else {
      return quebrou("resposta do greetd de tipo desconhecido");
    }
    return r;
  }

  std::optional<RespostaGreetd> GreetdCliente::criarSessao(const std::string& usuario) {
    return trocar(nlohmann::json{{"type", "create_session"}, {"username", usuario}}.dump());
  }

  std::optional<RespostaGreetd> GreetdCliente::responder(std::string_view segredo) {
    static constexpr std::string_view kInicio = R"({"type":"post_auth_message_response","response":")";
    std::vector<char> corpo;
    // reservado de uma vez: se o vetor crescesse, a cópia antiga ficaria solta com a senha
    corpo.reserve(kInicio.size() + segredo.size() * 6 + 2);
    corpo.insert(corpo.end(), kInicio.begin(), kInicio.end());
    escapar(corpo, segredo);
    corpo.push_back('"');
    corpo.push_back('}');
    auto r = trocar(std::string_view(corpo.data(), corpo.size()));
    sodium_memzero(corpo.data(), corpo.size());
    return r;
  }

  std::optional<RespostaGreetd> GreetdCliente::confirmarAviso() {
    return trocar(R"({"type":"post_auth_message_response","response":null})");
  }

  std::optional<RespostaGreetd> GreetdCliente::iniciarSessao(
      const std::vector<std::string>& comando, const std::vector<std::string>& ambiente
  ) {
    return trocar(nlohmann::json{{"type", "start_session"}, {"cmd", comando}, {"env", ambiente}}.dump());
  }

  std::optional<RespostaGreetd> GreetdCliente::cancelar() { return trocar(R"({"type":"cancel_session"})"); }

} // namespace norvald::entrada
