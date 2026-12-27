#pragma once

// Norvald OS (14/12/2026): as tarefas do Google Tasks dele, direto na API, com o token das Contas on-line.
// Sem cópia: o que se marca no celular aparece aqui e vice-versa, porque é a mesma tarefa (decisão de 13/12).
// NORVALD_DEMO: tarefas inventadas, só em memória; nesse modo o serviço nunca pede token nem chama a rede.
//   1 = cheio; vazio | carregando | sem-conta | sem-rede = os outros estados da tela.

#include "core/timer_manager.h"
#include "shell/norvald/google_tarefas_api.h"
#include "shell/norvald/tarefas_modelo.h"
#include "shell/norvald/tarefas_origens.h"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

class HttpClient;

namespace norvald {

  class GoaToken;

  class GoogleTarefas {
  public:
    enum class Situacao { Certo, SemConta, SemRede, Recusou };
    static constexpr std::chrono::milliseconds kPrazoDesfazer{5000};

    // `pasta`: onde ficam as origens; vazia = o estado da casca
    GoogleTarefas(HttpClient& http, GoaToken& token, const std::filesystem::path& pasta = {});

    void setAoMudar(std::function<void()> cb) { m_aoMudar = std::move(cb); }

    // Lê as listas e, de cada uma, as abertas e as feitas nos últimos 30 dias.
    void atualizar();

    // Mudam na hora na tela e mandam ao Google; quando a última escrita volta, relê tudo.
    void concluir(const std::string& listaId, const std::string& id, bool feita);
    void criar(const std::string& listaId, std::string titulo, std::string notas = {}, std::string vence = {},
               std::string pai = {}, std::string origem = {});
    // id estável: o do Google, que não muda ao editar e não é reaproveitado
    void definirOrigem(const std::string& id, const std::string& link);
    void trocarNotas(const std::string& listaId, const std::string& id, std::string notas);
    void editar(const std::string& listaId, const std::string& id, const tarefas::api::Edicao& edicao);
    void moverParaLista(const std::string& listaId, const std::string& id, const std::string& destino);
    void reordenar(const std::string& listaId, const std::string& id, int passo);
    void criarLista(std::string nome);
    // some na hora; o Google só fica sabendo depois de kPrazoDesfazer
    void apagar(const std::string& listaId, const std::string& id);
    void desfazerApagar();
    [[nodiscard]] bool temApagada() const noexcept { return !m_apagadas.empty(); }
    [[nodiscard]] bool escrevendo() const noexcept { return m_escritas > 0 || temApagada(); }

    // abertas e as feitas nas últimas 24 h (o que o painel do meio mostra)
    const std::vector<Tarefa>& tarefas() const noexcept { return m_tarefas; }
    // feitas há mais de 24 h, até 30 dias
    const std::vector<Tarefa>& concluidasAntigas() const noexcept { return m_antigas; }
    const std::vector<ListaDeTarefas>& listas() const noexcept { return m_listas; }
    const std::string& erro() const noexcept { return m_erro; }
    const std::string& falhaDeEscrita() const noexcept { return m_falhaDeEscrita; }
    Situacao situacao() const noexcept { return m_situacao; }
    bool lido() const noexcept { return m_lido; }
    // muda a cada alteração; a tela refaz a lista quando difere da que ela mostrou
    std::uint64_t revisao() const noexcept { return m_revisao; }

  private:
    using Resposta = std::function<void(bool ok, long status, std::string corpo)>;
    static constexpr long kSemToken = -1;
    struct Coleta;

    void chamar(std::string metodo, std::string url, std::string corpo, Resposta cb, bool repetir = true);
    void escrever(std::string metodo, std::string url, std::string corpo, std::string oQue,
                  std::function<void(const std::string& resposta)> depois = {});
    void lerListas(std::uint64_t geracao, std::string pagina, std::vector<ListaDeTarefas> ate);
    void lerTarefas(std::uint64_t geracao, std::shared_ptr<Coleta> coleta, std::size_t lista, bool feitas,
                    std::string pagina);
    void terminar(const Coleta& coleta);
    void mandarApagadas();
    void falhou(long status);
    void avisar();
    void semearDemo(const std::string& modo);

    HttpClient& m_http;
    GoaToken& m_token;
    std::function<void()> m_aoMudar;
    std::vector<Tarefa> m_tarefas;
    std::vector<Tarefa> m_antigas;
    std::vector<ListaDeTarefas> m_listas;
    std::vector<Tarefa> m_apagadas; // a primeira é a que a pessoa apagou; o resto são subtarefas
    Timer m_prazoApagar;
    tarefas::Origens m_origens;
    std::string m_erro;
    std::string m_falhaDeEscrita;
    Situacao m_situacao = Situacao::Certo;
    bool m_lido = false;
    bool m_demo = false;
    int m_demoId = 0;
    int m_escritas = 0;
    std::uint64_t m_geracao = 0;
    std::uint64_t m_revisao = 0;
  };

} // namespace norvald
