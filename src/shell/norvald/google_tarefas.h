#pragma once

// Norvald OS (14/12/2026): as tarefas do Google Tasks dele, direto na API, com o token das Contas on-line.
// Sem cópia: o que se marca no celular aparece aqui e vice-versa, porque é a mesma tarefa (decisão de 13/12).
// Substitui o google.py do plugin.

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

class HttpClient;

namespace norvald {

  class GoaToken;

  struct Tarefa {
    std::string listaId;
    std::string lista;
    std::string id;
    std::string titulo;
    std::string notas;
    std::string vence; // "AAAA-MM-DD" ou vazio
    bool feita = false;
  };

  struct ListaDeTarefas {
    std::string id;
    std::string nome;
  };

  class GoogleTarefas {
  public:
    GoogleTarefas(HttpClient& http, GoaToken& token);

    void setAoMudar(std::function<void()> cb) { m_aoMudar = std::move(cb); }

    // Lê as listas e, de cada uma, as abertas e as feitas nas últimas 24 h.
    void atualizar();

    // Mudam na hora na tela e mandam ao Google; ao voltar, relê tudo.
    void concluir(const std::string& listaId, const std::string& id, bool feita);
    void criar(const std::string& listaId, std::string titulo);
    void trocarNotas(const std::string& listaId, const std::string& id, std::string notas);

    const std::vector<Tarefa>& tarefas() const noexcept { return m_tarefas; }
    const std::vector<ListaDeTarefas>& listas() const noexcept { return m_listas; }
    const std::string& erro() const noexcept { return m_erro; }
    bool lido() const noexcept { return m_lido; }
    // muda a cada alteração; a tela refaz a lista quando difere da que ela mostrou
    std::uint64_t revisao() const noexcept { return m_revisao; }

  private:
    using Resposta = std::function<void(bool ok, long status, std::string corpo)>;

    void chamar(std::string metodo, std::string url, std::string corpo, Resposta cb, bool repetir = true);
    void lerListas(std::uint64_t geracao);
    void falhou(std::string erro);
    void avisar();

    HttpClient& m_http;
    GoaToken& m_token;
    std::function<void()> m_aoMudar;
    std::vector<Tarefa> m_tarefas;
    std::vector<ListaDeTarefas> m_listas;
    std::string m_erro;
    bool m_lido = false;
    std::uint64_t m_geracao = 0;
    std::uint64_t m_revisao = 0;
  };

} // namespace norvald
