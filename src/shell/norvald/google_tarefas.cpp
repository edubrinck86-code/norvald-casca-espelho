// Norvald OS: transporte e leitura. As escritas ficam em google_tarefas_escrita.cpp.
#include "shell/norvald/google_tarefas.h"

#include "core/log.h"
#include "util/file_utils.h"
#include "net/http_client.h"
#include "net/uri.h"
#include "shell/norvald/goa_token.h"

#include <algorithm>
#include <cstdlib>
#include <format>
#include <memory>

namespace norvald {
  namespace api = tarefas::api;

  namespace {

    constexpr Logger kLog("google-tarefas");

    std::string rfc3339Atras(std::chrono::hours quanto) {
      const auto t = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now() - quanto);
      return std::format("{:%Y-%m-%dT%H:%M:%S}Z", t);
    }

  } // namespace

  struct GoogleTarefas::Coleta {
    std::vector<ListaDeTarefas> listas;
    std::vector<std::vector<Tarefa>> porLista;
    std::size_t faltam = 0;
    long falha = 0; // status do último pedido que não deu certo
    bool ruim = false;
  };

  GoogleTarefas::GoogleTarefas(HttpClient& http, GoaToken& token, const std::filesystem::path& pasta)
      : m_http(http), m_token(token) {
    if (const char* demo = std::getenv("NORVALD_DEMO"); demo != nullptr && *demo != '\0' && std::string_view(demo) != "0") {
      m_demo = true;
      semearDemo(demo);
    } else if (!pasta.empty()) {
      m_origens.abrir(pasta / "origens.json");
    } else if (const std::string estado = FileUtils::stateDir(); !estado.empty()) {
      m_origens.abrir(estado + "/norvald-tarefas-origens.json");
    }
  }

  void GoogleTarefas::avisar() {
    ++m_revisao;
    if (m_aoMudar) {
      m_aoMudar();
    }
  }

  void GoogleTarefas::falhou(long status) {
    std::string erro;
    if (status == kSemToken) {
      m_situacao = Situacao::SemConta;
      erro = "Sem acesso ao Google pelas Contas on-line";
    } else if (status == 0) {
      m_situacao = Situacao::SemRede;
      erro = "Google sem resposta";
    } else {
      m_situacao = Situacao::Recusou;
      erro = status == 200 ? std::string("Resposta do Google ilegível") : std::format("Google respondeu {}", status);
    }
    kLog.warn("{}", erro);
    m_erro = std::move(erro);
    avisar();
  }

  void GoogleTarefas::chamar(std::string metodo, std::string url, std::string corpo, Resposta cb, bool repetir) {
    if (m_demo) {
      return; // demonstração: nunca toca no token nem na rede
    }
    m_token.pedir([this, metodo = std::move(metodo), url = std::move(url), corpo = std::move(corpo), cb = std::move(cb),
                   repetir](bool ok, const std::string& token) mutable {
      if (!ok) {
        cb(false, kSemToken, {});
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
        const long status = r.transportOk ? r.status : 0;
        cb(status >= 200 && status < 300, status, std::move(r.body));
      });
    });
  }

  void GoogleTarefas::atualizar() {
    // com escrita no ar, a leitura traria o estado velho; a última escrita relê
    if (m_demo || m_escritas > 0) {
      return;
    }
    lerListas(++m_geracao, {}, {});
  }

  void GoogleTarefas::lerListas(std::uint64_t geracao, std::string pagina, std::vector<ListaDeTarefas> ate) {
    std::string url = api::urlDasListas() + "?maxResults=100";
    if (!pagina.empty()) {
      url += "&pageToken=" + uri::encodeComponent(pagina);
    }
    chamar("GET", url, {}, [this, geracao, ate = std::move(ate)](bool ok, long status, const std::string& corpo) mutable {
      if (geracao != m_geracao) {
        return;
      }
      auto lida = ok ? api::lerListas(corpo) : std::nullopt;
      if (!lida) {
        falhou(status);
        return;
      }
      std::ranges::move(lida->itens, std::back_inserter(ate));
      if (!lida->proxima.empty()) {
        lerListas(geracao, lida->proxima, std::move(ate));
        return;
      }
      auto coleta = std::make_shared<Coleta>();
      coleta->listas = std::move(ate);
      coleta->porLista.resize(coleta->listas.size());
      coleta->faltam = coleta->listas.size() * 2;
      if (coleta->faltam == 0) {
        terminar(*coleta);
        return;
      }
      for (std::size_t i = 0; i < coleta->listas.size(); ++i) {
        lerTarefas(geracao, coleta, i, false, {});
        lerTarefas(geracao, coleta, i, true, {});
      }
    });
  }

  void GoogleTarefas::lerTarefas(std::uint64_t geracao, std::shared_ptr<Coleta> coleta, std::size_t lista, bool feitas,
                                 std::string pagina) {
    std::string url = api::urlDaLista(coleta->listas[lista].id) + "?maxResults=100";
    url += feitas ? "&showCompleted=true&showHidden=true&completedMin="
                        + uri::encodeComponent(rfc3339Atras(std::chrono::hours(24 * 30)))
                  : std::string("&showCompleted=false");
    if (!pagina.empty()) {
      url += "&pageToken=" + uri::encodeComponent(pagina);
    }
    chamar("GET", url, {}, [this, geracao, coleta, lista, feitas](bool ok, long status, const std::string& corpo) {
      auto lida = ok ? api::lerTarefas(corpo, coleta->listas[lista]) : std::nullopt;
      if (!lida) {
        coleta->ruim = true;
        coleta->falha = status;
      } else {
        for (auto& t : lida->itens) {
          // a 2ª leitura só aproveita as feitas (a 1ª já trouxe as abertas)
          if (t.feita == feitas && !t.titulo.empty()) {
            coleta->porLista[lista].push_back(std::move(t));
          }
        }
        if (!lida->proxima.empty() && geracao == m_geracao) {
          lerTarefas(geracao, coleta, lista, feitas, lida->proxima);
          return;
        }
      }
      if (--coleta->faltam > 0 || geracao != m_geracao) {
        return;
      }
      if (coleta->ruim) {
        falhou(coleta->falha);
        return;
      }
      terminar(*coleta);
    });
  }

  void GoogleTarefas::terminar(const Coleta& coleta) {
    const std::string ontem = rfc3339Atras(std::chrono::hours(24)).substr(0, 19);
    m_listas = coleta.listas;
    m_tarefas.clear();
    m_antigas.clear();
    for (const auto& v : coleta.porLista) {
      for (auto t : v) {
        // apagada esperando o prazo de desfazer: não volta para a tela
        if (std::ranges::find(m_apagadas, t.id, &Tarefa::id) != m_apagadas.end()) {
          continue;
        }
        t.origem = m_origens.de(t.id);
        const bool antiga = t.feita && t.concluidaEm.substr(0, 19) < ontem;
        (antiga ? m_antigas : m_tarefas).push_back(t);
      }
    }
    m_erro.clear();
    m_situacao = Situacao::Certo;
    m_lido = true;
    avisar();
  }

} // namespace norvald
