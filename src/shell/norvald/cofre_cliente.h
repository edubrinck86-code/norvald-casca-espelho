#pragma once

// Norvald OS (22/12/2026): fala com o norvald-cofre, o serviço que guarda chaves e senhas num KDBX, numa conta
// separada. Toda chamada é bloqueante e abre a própria conexão: a tela chama de uma thread.

#include "shell/norvald/cofre_segredo.h"

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace norvald {

  // o que a lista conhece; o valor só vem por revelar()
  struct CofreEntrada {
    std::string id;
    std::string tipo; // "chave", "senha" ou "app"
    std::string nome;
    std::string usuario;
    std::string site;
    std::string nota;
    std::int64_t valorDe = 0;
    // só de chave
    std::string endereco;
    int limite = 0; // chamadas por dia; 0 = sem limite
    std::string apelido;
    std::map<std::string, std::string> regras; // id do app → sempre, pedir, nunca
    int usosHoje = 0;
    std::int64_t ultimoUso = 0;
    std::string ultimoApp;
  };

  struct CofreEvento {
    std::int64_t quando = 0;
    std::string app;
    std::string chave;
    std::string feito;
    std::string detalhe;
  };

  // um app parado, esperando a decisão
  struct CofrePedido {
    std::uint64_t id = 0;
    std::string app;
    std::string appNome;
    std::string chave;
    std::string chaveNome;
    std::string endereco;
    std::string para; // dito pelo app
  };

  struct CofreResposta {
    std::string falha; // vazio = deu certo; "ausente" = o serviço não respondeu
    bool existe = false;
    bool aberto = false;
    int falta = 0;  // segundos até trancar sozinho
    int espera = 0; // segundos até aceitar outra senha
    std::string passe;
    std::string id;
    std::string copia; // arquivo cifrado, em base64
    std::vector<CofreEntrada> itens;
    std::vector<CofreEvento> historico;
    std::vector<CofrePedido> pedidos;
    std::uint64_t versao = 0;
    bool batidas = false; // um app precisou do cofre, nunca aberto desde que o computador ligou
    CofreSegredo valor;
    [[nodiscard]] bool ok() const noexcept { return falha.empty(); }
  };

  class CofreCliente {
  public:
    CofreCliente();
    explicit CofreCliente(std::string soquete) : m_soquete(std::move(soquete)) {}

    [[nodiscard]] CofreResposta estado() const;
    [[nodiscard]] CofreResposta criar(const std::string& senha) const;
    [[nodiscard]] CofreResposta abrir(const std::string& senha) const;
    [[nodiscard]] CofreResposta trocarSenha(const std::string& antiga, const std::string& nova) const;
    CofreResposta trancar() const;
    [[nodiscard]] CofreResposta listar(const std::string& passe) const;
    [[nodiscard]] CofreResposta revelar(const std::string& passe, const std::string& id) const;
    // `valor` nulo mantém o que já está guardado
    [[nodiscard]] CofreResposta guardar(const std::string& passe, const CofreEntrada& item, const std::string* valor) const;
    [[nodiscard]] CofreResposta apagar(const std::string& passe, const std::string& id) const;
    [[nodiscard]] CofreResposta copia(const std::string& passe) const;
    [[nodiscard]] CofreResposta gerar(int tamanho) const;
    [[nodiscard]] CofreResposta novoApp(const std::string& passe, const std::string& nome) const;
    [[nodiscard]] CofreResposta regra(const std::string& passe, const std::string& chave, const std::string& app,
                                      const std::string& regra) const;
    [[nodiscard]] CofreResposta historico(const std::string& passe) const;
    [[nodiscard]] CofreResposta decidir(const std::string& passe, std::uint64_t pedido, const std::string& decisao) const;
    // fica parado até haver novidade depois de `versao`
    [[nodiscard]] CofreResposta aguardar(std::uint64_t versao) const;

    [[nodiscard]] static CofreResposta lerResposta(std::string_view linha);

  private:
    [[nodiscard]] CofreResposta pedir(std::string linha, int segundos = 20) const;

    std::string m_soquete;
  };

} // namespace norvald
