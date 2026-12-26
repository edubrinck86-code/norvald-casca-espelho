#include "shell/entrada/fluxo_entrada.h"

#include "shell/entrada/sessoes_entrada.h"

#include <utility>

namespace norvald::entrada {

  namespace {
    using Estado = ResultadoEntrada::Estado;
    constexpr int kMaisPerguntas = 16; // PAM que repete sem fim não pode travar a tela
  } // namespace

  ResultadoEntrada FluxoEntrada::falhar(Estado estado, std::string mensagem) {
    // sem cancelar, o greetd recusa a próxima tentativa ("já há uma sessão sendo configurada")
    cancelar();
    if (!m_avisos.empty()) {
      mensagem = mensagem.empty() ? m_avisos : mensagem + " " + m_avisos;
    }
    return {.estado = estado, .mensagem = std::move(mensagem)};
  }

  void FluxoEntrada::cancelar() {
    if (m_cliente.conectado()) {
      (void)m_cliente.cancelar();
      m_cliente.fechar();
    }
  }

  ResultadoEntrada
  FluxoEntrada::entrar(const std::string& usuario, std::string_view senha, const Sessao& sessao) {
    cancelar();
    m_avisos.clear();
    if (!m_cliente.conectar(m_socket, m_limite)) {
      return {.estado = Estado::Falha, .mensagem = "Sem resposta do serviço de entrada: " + m_cliente.falha()};
    }
    auto r = m_cliente.criarSessao(usuario);
    if (!r.has_value()) {
      return {.estado = Estado::Falha, .mensagem = m_cliente.falha()};
    }
    return seguir(std::move(*r), senha, sessao);
  }

  ResultadoEntrada FluxoEntrada::responder(std::string_view resposta, const Sessao& sessao) {
    m_avisos.clear();
    auto r = m_cliente.responder(resposta);
    if (!r.has_value()) {
      return {.estado = Estado::Falha, .mensagem = m_cliente.falha()};
    }
    return seguir(std::move(*r), {}, sessao);
  }

  ResultadoEntrada FluxoEntrada::seguir(RespostaGreetd r, std::string_view senha, const Sessao& sessao) {
    bool usouSenha = senha.empty();
    for (int passo = 0; passo < kMaisPerguntas; ++passo) {
      if (r.tipo == RespostaGreetd::Tipo::Erro) {
        return r.erroDeSenha ? falhar(Estado::SenhaErrada, "Senha incorreta.") : falhar(Estado::Falha, r.texto);
      }
      std::optional<RespostaGreetd> proxima;
      if (r.tipo == RespostaGreetd::Tipo::Sucesso) {
        auto inicio = m_cliente.iniciarSessao({sessao.comando}, SessoesEntrada::ambiente(sessao));
        if (!inicio.has_value()) {
          return {.estado = Estado::Falha, .mensagem = m_cliente.falha()};
        }
        if (inicio->tipo != RespostaGreetd::Tipo::Sucesso) {
          return falhar(Estado::Falha, "A sessão não abriu: " + inicio->texto);
        }
        m_cliente.fechar();
        return {.estado = Estado::Iniciada, .mensagem = {}};
      }
      switch (r.pedido) {
      case RespostaGreetd::Pedido::Info:
      case RespostaGreetd::Pedido::Aviso:
        m_avisos += m_avisos.empty() ? r.texto : " " + r.texto;
        proxima = m_cliente.confirmarAviso();
        break;
      case RespostaGreetd::Pedido::Segredo:
        if (!usouSenha) {
          usouSenha = true;
          proxima = m_cliente.responder(senha);
          break;
        }
        return {.estado = Estado::Pergunta, .mensagem = r.texto, .secreta = true};
      case RespostaGreetd::Pedido::Visivel:
        // nunca mandar a senha para uma pergunta que ecoa
        return {.estado = Estado::Pergunta, .mensagem = r.texto, .secreta = false};
      }
      if (!proxima.has_value()) {
        return {.estado = Estado::Falha, .mensagem = m_cliente.falha()};
      }
      r = std::move(*proxima);
    }
    return falhar(Estado::Falha, "O serviço de entrada não parou de perguntar.");
  }

} // namespace norvald::entrada
