// Norvald OS: o que muda as tarefas. Sempre primeiro na memória, depois no Google.
#include "shell/norvald/google_tarefas.h"

#include "shell/norvald/tarefas_memoria.h"

#include <algorithm>
#include <format>

namespace norvald {
  namespace api = tarefas::api;

  namespace {

    std::string agoraRfc3339() {
      const auto t = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
      return std::format("{:%Y-%m-%dT%H:%M:%S}Z", t);
    }

  } // namespace

  void GoogleTarefas::escrever(std::string metodo, std::string url, std::string corpo, std::string oQue,
                               std::function<void(const std::string&)> depois) {
    if (m_demo) {
      return;
    }
    ++m_escritas;
    ++m_geracao; // leitura em andamento ficou velha
    m_falhaDeEscrita.clear();
    chamar(std::move(metodo), std::move(url), std::move(corpo),
           [this, oQue = std::move(oQue), depois = std::move(depois)](bool ok, long status, const std::string& resposta) {
             if (ok && depois) {
               depois(resposta);
             }
             if (!ok) {
               m_falhaDeEscrita = std::format("Não consegui {} no Google", oQue);
               falhou(status);
             }
             if (--m_escritas == 0) {
               atualizar();
             }
           });
  }

  void GoogleTarefas::concluir(const std::string& listaId, const std::string& id, bool feita) {
    Tarefa* t = tarefas::achar(m_tarefas, id);
    if (t == nullptr) {
      // desmarcar uma antiga: volta para as abertas
      if (const Tarefa* velha = tarefas::achar(m_antigas, id); velha != nullptr) {
        m_tarefas.push_back(*velha);
        std::erase_if(m_antigas, [&](const Tarefa& x) { return x.id == id; });
        t = tarefas::achar(m_tarefas, id);
      }
    }
    if (t == nullptr) {
      return;
    }
    t->feita = feita;
    t->concluidaEm = feita ? agoraRfc3339() : std::string{};
    avisar();
    escrever("PATCH", api::urlDaTarefa(listaId, id), api::corpoDeConcluir(feita), "marcar a tarefa");
  }

  void GoogleTarefas::criar(const std::string& listaId, std::string titulo, std::string notas, std::string vence,
                            std::string pai, std::string origem) {
    if (listaId.empty() || titulo.empty()) {
      return;
    }
    Tarefa nova;
    nova.listaId = listaId;
    for (const auto& l : m_listas) {
      if (l.id == listaId) {
        nova.lista = l.nome;
      }
    }
    nova.id = m_demo ? std::format("demo-novo-{}", ++m_demoId) : std::string{}; // o Google dá o id na releitura
    nova.titulo = titulo;
    nova.notas = notas;
    nova.vence = vence;
    nova.pai = pai;
    nova.origem = tarefas::ehOrigem(origem) ? origem : std::string{};
    m_origens.definir(nova.id, nova.origem); // no Google de verdade o id só chega na resposta
    tarefas::inserirNoTopo(m_tarefas, std::move(nova));
    avisar();
    std::string url = api::urlDaLista(listaId);
    if (!pai.empty()) {
      url += "?parent=" + pai;
    }
    escrever("POST", url, api::corpoDeCriar(titulo, notas, vence), "criar a tarefa",
             [this, origem](const std::string& resposta) { m_origens.definir(api::lerId(resposta), origem); });
  }

  void GoogleTarefas::definirOrigem(const std::string& id, const std::string& link) {
    Tarefa* t = tarefas::achar(m_tarefas, id);
    if (t == nullptr || (!link.empty() && !tarefas::ehOrigem(link))) {
      return;
    }
    t->origem = link;
    m_origens.definir(id, link);
    avisar();
  }

  void GoogleTarefas::trocarNotas(const std::string& listaId, const std::string& id, std::string notas) {
    api::Edicao e;
    e.notas = std::move(notas);
    editar(listaId, id, e);
  }

  void GoogleTarefas::editar(const std::string& listaId, const std::string& id, const api::Edicao& edicao) {
    Tarefa* t = tarefas::achar(m_tarefas, id);
    if (t == nullptr || (!edicao.titulo && !edicao.notas && !edicao.vence)) {
      return;
    }
    if (edicao.titulo) t->titulo = *edicao.titulo;
    if (edicao.notas) t->notas = *edicao.notas;
    if (edicao.vence) t->vence = *edicao.vence;
    avisar();
    escrever("PATCH", api::urlDaTarefa(listaId, id), api::corpoDeEditar(edicao), "salvar a tarefa");
  }

  void GoogleTarefas::moverParaLista(const std::string& listaId, const std::string& id, const std::string& destino) {
    const auto l = std::ranges::find(m_listas, destino, &ListaDeTarefas::id);
    if (l == m_listas.end() || l->id.empty() || destino == listaId || tarefas::achar(m_tarefas, id) == nullptr) {
      return;
    }
    tarefas::trocarDeLista(m_tarefas, id, *l);
    avisar();
    escrever("POST", api::urlDeMover(listaId, id, destino, {}, {}), {}, "mudar a tarefa de lista",
             [this, id = std::string(id)](const std::string& resposta) { m_origens.trocarId(id, api::lerId(resposta)); });
  }

  void GoogleTarefas::reordenar(const std::string& listaId, const std::string& id, int passo) {
    const auto anterior = tarefas::reordenar(m_tarefas, id, passo);
    if (!anterior) {
      return;
    }
    const Tarefa* t = tarefas::achar(m_tarefas, id);
    const std::string pai = t != nullptr ? t->pai : std::string{};
    avisar();
    escrever("POST", api::urlDeMover(listaId, id, {}, pai, *anterior), {}, "reordenar");
  }

  void GoogleTarefas::criarLista(std::string nome) {
    if (nome.empty()) {
      return;
    }
    m_listas.push_back({m_demo ? std::format("demo-lista-{}", ++m_demoId) : std::string{}, nome});
    avisar();
    escrever("POST", api::urlDasListas(), api::corpoDeLista(nome), "criar a lista");
  }

  void GoogleTarefas::apagar(const std::string& listaId, const std::string& id) {
    if (const Tarefa* t = tarefas::achar(m_tarefas, id); t == nullptr || t->listaId != listaId) {
      return;
    }
    mandarApagadas(); // só a última apagada tem volta
    m_apagadas = tarefas::retirar(m_tarefas, id);
    m_prazoApagar.start(kPrazoDesfazer, [this] {
      mandarApagadas();
      avisar();
    });
    avisar();
  }

  void GoogleTarefas::desfazerApagar() {
    m_prazoApagar.stop();
    tarefas::devolver(m_tarefas, std::move(m_apagadas));
    m_apagadas.clear();
    avisar();
  }

  void GoogleTarefas::mandarApagadas() {
    m_prazoApagar.stop();
    if (m_apagadas.empty()) {
      return;
    }
    const std::string id = m_apagadas.front().id;
    const std::string url = api::urlDaTarefa(m_apagadas.front().listaId, id);
    m_apagadas.clear();
    escrever("DELETE", url, {}, "apagar a tarefa", [this, id](const std::string&) { m_origens.definir(id, {}); });
  }

} // namespace norvald
