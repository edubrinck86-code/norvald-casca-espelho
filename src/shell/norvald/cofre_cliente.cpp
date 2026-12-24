#include "shell/norvald/cofre_cliente.h"

#include <cstdlib>
#include <cstring>
#include <nlohmann/json.hpp>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>

namespace norvald {
  namespace {

    using Json = nlohmann::json;

    CofreResposta falhou(const char* nome) {
      CofreResposta r;
      r.falha = nome;
      return r;
    }

    // texto que não é UTF-8 faz o dump lançar; vira linha vazia, que pedir() recusa
    std::string emLinha(Json& j) {
      try {
        return j.dump() + "\n";
      } catch (const Json::exception&) {
        return {};
      }
    }

    class Descritor {
    public:
      explicit Descritor(int fd) : m_fd(fd) {}
      ~Descritor() {
        if (m_fd >= 0) {
          ::close(m_fd);
        }
      }
      Descritor(const Descritor&) = delete;
      Descritor& operator=(const Descritor&) = delete;
      [[nodiscard]] int fd() const noexcept { return m_fd; }

    private:
      int m_fd;
    };

    std::string caminhoPadrao() {
      const char* teste = std::getenv("NORVALD_COFRE_SOQUETE"); // a tela invisível usa um cofre de mentira
      return teste != nullptr && *teste != '\0' ? teste : "/run/norvald-cofre.sock";
    }

  } // namespace

  CofreCliente::CofreCliente() : m_soquete(caminhoPadrao()) {}

  CofreResposta CofreCliente::pedir(std::string linha, int segundos) const {
    if (linha.empty()) {
      return falhou("invalido");
    }
    CofreSegredo envio; // zera o pedido ao sair: ele leva senha
    std::vector<std::uint8_t> bytes(linha.begin(), linha.end());
    envio.assumir(bytes);
    sodium_memzero(linha.data(), linha.size());

    const Descritor s(::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0));
    sockaddr_un para{};
    para.sun_family = AF_UNIX;
    if (s.fd() < 0 || m_soquete.size() >= sizeof(para.sun_path)) {
      return falhou("ausente");
    }
    std::memcpy(para.sun_path, m_soquete.c_str(), m_soquete.size());
    const timeval prazo{.tv_sec = segundos, .tv_usec = 0};
    ::setsockopt(s.fd(), SOL_SOCKET, SO_RCVTIMEO, &prazo, sizeof(prazo));
    ::setsockopt(s.fd(), SOL_SOCKET, SO_SNDTIMEO, &prazo, sizeof(prazo));
    if (::connect(s.fd(), reinterpret_cast<const sockaddr*>(&para), sizeof(para)) != 0) {
      return falhou("ausente");
    }
    for (std::string_view falta = envio.texto(); !falta.empty();) {
      const auto n = ::send(s.fd(), falta.data(), falta.size(), MSG_NOSIGNAL);
      if (n <= 0) {
        return falhou("ausente");
      }
      falta.remove_prefix(static_cast<std::size_t>(n));
    }
    std::vector<std::uint8_t> chegou;
    chegou.reserve(64 * 1024);
    std::uint8_t parte[4096];
    while (chegou.empty() || chegou.back() != '\n') {
      const auto n = ::recv(s.fd(), parte, sizeof(parte), 0);
      if (n <= 0) {
        break;
      }
      chegou.insert(chegou.end(), parte, parte + n);
    }
    sodium_memzero(parte, sizeof(parte));
    CofreSegredo resposta;
    resposta.assumir(chegou);
    return lerResposta(resposta.texto());
  }

  CofreResposta CofreCliente::lerResposta(std::string_view linha) {
    if (linha.empty() || linha.back() != '\n') {
      return falhou("ausente");
    }
    try {
      auto j = Json::parse(linha);
      CofreResposta r;
      if (!j.at("ok").get<bool>()) {
        r.falha = j.value("falha", "invalido");
      }
      r.existe = j.value("existe", false);
      r.aberto = j.value("aberto", false);
      r.falta = j.value("falta", 0);
      r.espera = j.value("espera", 0);
      r.passe = j.value("passe", "");
      r.id = j.value("id", "");
      r.copia = j.value("copia", "");
      if (const auto v = j.find("valor"); v != j.end()) {
        auto& texto = v->get_ref<std::string&>();
        std::vector<std::uint8_t> b(texto.begin(), texto.end());
        sodium_memzero(texto.data(), texto.size());
        r.valor.assumir(b);
      }
      if (const auto itens = j.find("itens"); itens != j.end()) {
        for (const auto& i : *itens) {
          r.itens.push_back({.id = i.value("id", ""),
                             .tipo = i.value("tipo", ""),
                             .nome = i.value("nome", ""),
                             .usuario = i.value("usuario", ""),
                             .site = i.value("site", ""),
                             .nota = i.value("nota", ""),
                             .valorDe = i.value("valor_de", std::int64_t{0}),
                             .endereco = i.value("endereco", ""),
                             .limite = i.value("limite", 0),
                             .apelido = i.value("apelido", ""),
                             .regras = i.value("regras", std::map<std::string, std::string>{}),
                             .usosHoje = i.value("usos_hoje", 0),
                             .ultimoUso = i.value("ultimo_uso", std::int64_t{0}),
                             .ultimoApp = i.value("ultimo_app", "")});
        }
      }
      r.versao = j.value("versao", std::uint64_t{0});
      r.batidas = j.value("batidas", false);
      if (const auto h = j.find("historico"); h != j.end()) {
        for (const auto& i : *h) {
          r.historico.push_back({.quando = i.value("quando", std::int64_t{0}),
                                 .app = i.value("app", ""),
                                 .chave = i.value("chave", ""),
                                 .feito = i.value("feito", ""),
                                 .detalhe = i.value("detalhe", "")});
        }
      }
      if (const auto p = j.find("pedidos"); p != j.end()) {
        for (const auto& i : *p) {
          r.pedidos.push_back({.id = i.value("id", std::uint64_t{0}),
                               .app = i.value("app", ""),
                               .appNome = i.value("app_nome", ""),
                               .chave = i.value("chave", ""),
                               .chaveNome = i.value("chave_nome", ""),
                               .endereco = i.value("endereco", ""),
                               .para = i.value("para", "")});
        }
      }
      return r;
    } catch (const Json::exception&) {
      return falhou("ausente");
    }
  }

  CofreResposta CofreCliente::estado() const { return pedir("{\"op\":\"estado\"}\n"); }
  CofreResposta CofreCliente::trancar() const { return pedir("{\"op\":\"trancar\"}\n"); }

  CofreResposta CofreCliente::criar(const std::string& senha) const {
    Json j{{"op", "criar"}, {"senha", senha}};
    return pedir(emLinha(j));
  }
  CofreResposta CofreCliente::abrir(const std::string& senha) const {
    Json j{{"op", "abrir"}, {"senha", senha}};
    return pedir(emLinha(j));
  }
  CofreResposta CofreCliente::trocarSenha(const std::string& antiga, const std::string& nova) const {
    Json j{{"op", "trocar_senha"}, {"antiga", antiga}, {"nova", nova}};
    return pedir(emLinha(j));
  }
  CofreResposta CofreCliente::listar(const std::string& passe) const {
    Json j{{"op", "listar"}, {"passe", passe}};
    return pedir(emLinha(j));
  }
  CofreResposta CofreCliente::revelar(const std::string& passe, const std::string& id) const {
    Json j{{"op", "revelar"}, {"passe", passe}, {"id", id}};
    return pedir(emLinha(j));
  }
  CofreResposta CofreCliente::guardar(const std::string& passe, const CofreEntrada& i, const std::string* valor) const {
    Json j{{"op", "guardar"},
           {"passe", passe},
           {"item",
            {{"id", i.id}, {"tipo", i.tipo}, {"nome", i.nome}, {"usuario", i.usuario}, {"site", i.site}, {"nota", i.nota}, {"endereco", i.endereco}, {"limite", i.limite}}}};
    if (valor != nullptr) {
      j["valor"] = *valor;
    }
    return pedir(emLinha(j));
  }
  CofreResposta CofreCliente::apagar(const std::string& passe, const std::string& id) const {
    Json j{{"op", "apagar"}, {"passe", passe}, {"id", id}};
    return pedir(emLinha(j));
  }
  CofreResposta CofreCliente::copia(const std::string& passe) const {
    Json j{{"op", "copia"}, {"passe", passe}};
    return pedir(emLinha(j));
  }
  CofreResposta CofreCliente::gerar(int tamanho) const {
    Json j{{"op", "gerar"}, {"tamanho", tamanho}};
    return pedir(emLinha(j));
  }
  CofreResposta CofreCliente::novoApp(const std::string& passe, const std::string& nome) const {
    Json j{{"op", "novo_app"}, {"passe", passe}, {"nome", nome}};
    return pedir(emLinha(j));
  }
  CofreResposta CofreCliente::regra(const std::string& passe, const std::string& chave, const std::string& app,
                                    const std::string& regra) const {
    Json j{{"op", "regra"}, {"passe", passe}, {"chave", chave}, {"app", app}, {"regra", regra}};
    return pedir(emLinha(j));
  }
  CofreResposta CofreCliente::historico(const std::string& passe) const {
    Json j{{"op", "historico"}, {"passe", passe}};
    return pedir(emLinha(j));
  }
  CofreResposta CofreCliente::decidir(const std::string& passe, std::uint64_t pedido, const std::string& decisao) const {
    Json j{{"op", "decidir"}, {"passe", passe}, {"id", pedido}, {"decisao", decisao}};
    return pedir(emLinha(j));
  }
  CofreResposta CofreCliente::aguardar(std::uint64_t versao) const {
    Json j{{"op", "aguardar"}, {"versao", versao}};
    return pedir(emLinha(j), 0); // sem prazo: a conexão cai se o serviço parar
  }

} // namespace norvald
