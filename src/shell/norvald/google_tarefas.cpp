#include "shell/norvald/google_tarefas.h"

#include "core/log.h"
#include "net/http_client.h"
#include "net/uri.h"
#include "shell/norvald/goa_token.h"

#include <algorithm>
#include <chrono>
#include <format>
#include <memory>
#include <nlohmann/json.hpp>

namespace norvald {
  namespace {

    constexpr Logger kLog("google-tarefas");
    constexpr std::string_view kApi = "https://tasks.googleapis.com/tasks/v1";

    std::string texto(const nlohmann::json& j, const char* campo) {
      const auto it = j.find(campo);
      return it != j.end() && it->is_string() ? it->get<std::string>() : std::string{};
    }

    // RFC 3339 em UTC, para o completedMin
    std::string ontemRfc3339() {
      const auto ontem = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now() - std::chrono::hours(24));
      return std::format("{:%Y-%m-%dT%H:%M:%S}Z", ontem);
    }

    Tarefa daApi(const nlohmann::json& t, const ListaDeTarefas& lista) {
      Tarefa saida;
      saida.listaId = lista.id;
      saida.lista = lista.nome;
      saida.id = texto(t, "id");
      saida.titulo = texto(t, "title");
      saida.notas = texto(t, "notes");
      saida.vence = texto(t, "due").substr(0, 10);
      saida.feita = texto(t, "status") == "completed";
      return saida;
    }

  } // namespace

  GoogleTarefas::GoogleTarefas(HttpClient& http, GoaToken& token) : m_http(http), m_token(token) {}

  void GoogleTarefas::avisar() {
    ++m_revisao;
    if (m_aoMudar) {
      m_aoMudar();
    }
  }

  void GoogleTarefas::falhou(std::string erro) {
    kLog.warn("{}", erro);
    m_erro = std::move(erro);
    avisar();
  }

  void GoogleTarefas::chamar(std::string metodo, std::string url, std::string corpo, Resposta cb, bool repetir) {
    m_token.pedir([this, metodo = std::move(metodo), url = std::move(url), corpo = std::move(corpo), cb = std::move(cb),
                   repetir](bool ok, const std::string& token) mutable {
      if (!ok) {
        cb(false, 0, "sem acesso ao Google pelas Contas on-line");
        return;
      }
      HttpRequest req;
      req.method = metodo;
      req.url = url;
      req.headers = {"Authorization: Bearer " + token, "Content-Type: application/json"};
      req.body = corpo;
      m_http.request(std::move(req), [this, metodo, url, corpo, cb = std::move(cb), repetir](HttpResponse r) mutable {
        if (r.transportOk && r.status == 401 && repetir) {
          // token vencido ou revogado: pede outro uma vez
          m_token.esquecer();
          chamar(std::move(metodo), std::move(url), std::move(corpo), std::move(cb), false);
          return;
        }
        const bool certo = r.transportOk && r.status >= 200 && r.status < 300;
        cb(certo, r.status, std::move(r.body));
      });
    });
  }

  void GoogleTarefas::atualizar() {
    const std::uint64_t geracao = ++m_geracao;
    lerListas(geracao);
  }

  void GoogleTarefas::lerListas(std::uint64_t geracao) {
    chamar("GET", std::string(kApi) + "/users/@me/lists?maxResults=100", {},
           [this, geracao](bool ok, long status, const std::string& corpo) {
             if (geracao != m_geracao) {
               return;
             }
             if (!ok) {
               falhou(status == 0 ? "Google sem resposta" : std::format("Google respondeu {}", status));
               return;
             }
             std::vector<ListaDeTarefas> listas;
             try {
               for (const auto& l : nlohmann::json::parse(corpo).value("items", nlohmann::json::array())) {
                 listas.push_back({texto(l, "id"), texto(l, "title")});
               }
             } catch (const nlohmann::json::exception&) {
               falhou("resposta do Google ilegível");
               return;
             }
             if (listas.empty()) {
               m_listas.clear();
               m_tarefas.clear();
               m_erro.clear();
               m_lido = true;
               avisar();
               return;
             }

             // 2 pedidos por lista (abertas; feitas nas últimas 24 h); junta tudo quando o último volta
             struct Coleta {
               std::vector<ListaDeTarefas> listas;
               std::vector<std::vector<Tarefa>> porLista;
               std::size_t faltam = 0;
               std::string erro;
             };
             auto coleta = std::make_shared<Coleta>();
             coleta->listas = listas;
             coleta->porLista.resize(listas.size());
             coleta->faltam = listas.size() * 2;
             const std::string ontem = uri::encodeComponent(ontemRfc3339());

             for (std::size_t i = 0; i < listas.size(); ++i) {
               const std::string base = std::string(kApi) + "/lists/" + uri::encodeComponent(listas[i].id) + "/tasks?";
               const std::string urls[2] = {
                   base + "showCompleted=false&maxResults=100",
                   base + "showCompleted=true&showHidden=true&maxResults=100&completedMin=" + ontem,
               };
               for (int parte = 0; parte < 2; ++parte) {
                 chamar("GET", urls[parte], {}, [this, geracao, coleta, i, parte](bool ok2, long st, const std::string& c) {
                   if (!ok2) {
                     coleta->erro = st == 0 ? "Google sem resposta" : std::format("Google respondeu {}", st);
                   } else {
                     try {
                       for (const auto& t : nlohmann::json::parse(c).value("items", nlohmann::json::array())) {
                         Tarefa tarefa = daApi(t, coleta->listas[i]);
                         // a 2ª leitura só traz as feitas (a 1ª já trouxe as abertas)
                         if ((parte == 0) != tarefa.feita && !tarefa.titulo.empty()) {
                           coleta->porLista[i].push_back(std::move(tarefa));
                         }
                       }
                     } catch (const nlohmann::json::exception&) {
                       coleta->erro = "resposta do Google ilegível";
                     }
                   }
                   if (--coleta->faltam > 0 || geracao != m_geracao) {
                     return;
                   }
                   if (!coleta->erro.empty()) {
                     falhou(coleta->erro);
                     return;
                   }
                   m_listas = coleta->listas;
                   m_tarefas.clear();
                   for (auto& v : coleta->porLista) {
                     std::ranges::move(v, std::back_inserter(m_tarefas));
                   }
                   m_erro.clear();
                   m_lido = true;
                   avisar();
                 });
               }
             }
           });
  }

  void GoogleTarefas::concluir(const std::string& listaId, const std::string& id, bool feita) {
    for (auto& t : m_tarefas) {
      if (t.id == id) {
        t.feita = feita;
      }
    }
    avisar();
    const nlohmann::json corpo =
        feita ? nlohmann::json{{"status", "completed"}} : nlohmann::json{{"status", "needsAction"}, {"completed", nullptr}};
    chamar("PATCH", std::string(kApi) + "/lists/" + uri::encodeComponent(listaId) + "/tasks/" + uri::encodeComponent(id),
           corpo.dump(), [this](bool ok, long status, const std::string&) {
             if (!ok) {
               falhou(std::format("não consegui marcar a tarefa (Google {})", status));
             }
             atualizar();
           });
  }

  void GoogleTarefas::criar(const std::string& listaId, std::string titulo) {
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
    nova.titulo = titulo;
    m_tarefas.insert(m_tarefas.begin(), nova);
    avisar();
    const nlohmann::json corpo{{"title", std::move(titulo)}};
    chamar("POST", std::string(kApi) + "/lists/" + uri::encodeComponent(listaId) + "/tasks", corpo.dump(),
           [this](bool ok, long status, const std::string&) {
             if (!ok) {
               falhou(std::format("não consegui criar a tarefa (Google {})", status));
             }
             atualizar();
           });
  }

  void GoogleTarefas::trocarNotas(const std::string& listaId, const std::string& id, std::string notas) {
    for (auto& t : m_tarefas) {
      if (t.id == id) {
        t.notas = notas;
      }
    }
    avisar();
    const nlohmann::json corpo{{"notes", std::move(notas)}};
    chamar("PATCH", std::string(kApi) + "/lists/" + uri::encodeComponent(listaId) + "/tasks/" + uri::encodeComponent(id),
           corpo.dump(), [this](bool ok, long status, const std::string&) {
             if (!ok) {
               falhou(std::format("não consegui salvar as notas (Google {})", status));
             }
             atualizar();
           });
  }

} // namespace norvald
