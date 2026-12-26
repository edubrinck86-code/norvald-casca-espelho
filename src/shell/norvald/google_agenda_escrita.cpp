#include "shell/norvald/google_agenda_escrita.h"

#include "core/log.h"
#include "net/http_client.h"
#include "shell/norvald/agenda_google_json.h"
#include "shell/norvald/goa_token.h"

#include <format>

namespace norvald::agenda {

  namespace {
    constexpr Logger kLog("google-agenda");
  }

  GoogleAgendaEscrita::GoogleAgendaEscrita(HttpClient& http, GoaToken& token, Fuso fuso)
      : m_http(http), m_token(token), m_fuso(fuso) {}

  std::string GoogleAgendaEscrita::erroDe(long status) {
    if (status >= 200 && status < 300) {
      return {};
    }
    if (status == 0) {
      return "Google sem resposta";
    }
    if (status == 403) {
      return "O Google não deixou: você não pode mudar este evento";
    }
    return std::format("Google respondeu {}", status);
  }

  void GoogleAgendaEscrita::chamar(
      std::string metodo, std::string url, std::string corpo, Resposta cb, bool repetir
  ) {
    m_token.pedir([this, metodo = std::move(metodo), url = std::move(url), corpo = std::move(corpo),
                   cb = std::move(cb), repetir](bool ok, const std::string& token) mutable {
      if (!ok) {
        cb(0, {});
        return;
      }
      HttpRequest req;
      req.method = metodo;
      req.url = url;
      req.headers = {"Authorization: Bearer " + token, "Content-Type: application/json"};
      req.body = corpo;
      // o POST sem corpo (mover) ainda precisa dizer o tamanho
      if (metodo == "POST" && corpo.empty()) {
        req.body = "{}";
      }
      m_http.request(std::move(req), [this, metodo, url, corpo, cb = std::move(cb), repetir](HttpResponse r) mutable {
        if (r.transportOk && r.status == 401 && repetir) {
          m_token.esquecer();
          chamar(std::move(metodo), std::move(url), std::move(corpo), std::move(cb), false);
          return;
        }
        cb(r.transportOk ? r.status : 0, r.body);
      });
    });
  }

  void GoogleAgendaEscrita::criar(const Rascunho& r, Fim fim) {
    chamar("POST", urlDosEventos(r.agendaId), corpoDeCriar(r, m_fuso).dump(),
           [fim = std::move(fim)](long status, const std::string& corpo) {
             const auto erro = erroDe(status);
             std::string id;
             if (erro.empty()) {
               const auto j = nlohmann::json::parse(corpo, nullptr, false);
               if (j.is_object()) {
                 id = j.value("id", std::string{});
               }
             } else {
               kLog.warn("criar: {}", status);
             }
             fim(erro, id);
           });
  }

  void GoogleAgendaEscrita::patch(
      const std::string& agendaId, const std::string& id, const std::string& corpo, Fim fim
  ) {
    chamar("PATCH", urlDoEvento(agendaId, id), corpo, [fim = std::move(fim), id](long status, const std::string&) {
      if (!erroDe(status).empty()) {
        kLog.warn("alterar: {}", status);
      }
      fim(erroDe(status), id);
    });
  }

  void GoogleAgendaEscrita::alterar(const Evento& antes, const Rascunho& depois, Alcance alcance, Fim fim) {
    const Rascunho de = rascunhoDe(antes);
    if (alcance == Alcance::Todos && !antes.serieId.empty()) {
      chamar("GET", urlDeLer(antes.agendaId, antes.serieId), {},
             [this, de, depois, agendaId = antes.agendaId, serie = antes.serieId,
              fim = std::move(fim)](long status, const std::string& corpo) {
               if (const auto erro = erroDe(status); !erro.empty()) {
                 fim(erro, {});
                 return;
               }
               const auto mestre = nlohmann::json::parse(corpo, nullptr, false);
               const auto novo = mestre.is_object() ? corpoDaSerie(mestre, de, depois, m_fuso) : std::nullopt;
               if (!novo) {
                 fim("Esta mudança só vale para um evento da série", {});
                 return;
               }
               patch(agendaId, serie, novo->dump(), fim);
             });
      return;
    }
    const auto corpo = corpoDeAlterar(de, depois, m_fuso);
    // trocar de agenda é outra chamada (move); depois dela o resto vai para a agenda nova
    if (depois.agendaId != antes.agendaId) {
      chamar("POST", urlDeMover(antes.agendaId, antes.id, depois.agendaId), {},
             [this, corpo, destino = depois.agendaId, id = antes.id,
              fim = std::move(fim)](long status, const std::string&) {
               if (const auto erro = erroDe(status); !erro.empty()) {
                 fim(erro, {});
               } else if (corpo.empty()) {
                 fim({}, id);
               } else {
                 patch(destino, id, corpo.dump(), fim);
               }
             });
      return;
    }
    if (corpo.empty()) {
      fim({}, antes.id);
      return;
    }
    patch(antes.agendaId, antes.id, corpo.dump(), std::move(fim));
  }

  void GoogleAgendaEscrita::apagar(const Evento& e, Alcance alcance, Fim fim) {
    const std::string& id = alcance == Alcance::Todos && !e.serieId.empty() ? e.serieId : e.id;
    chamar("DELETE", urlDoEvento(e.agendaId, id), {}, [fim = std::move(fim)](long status, const std::string&) {
      // 410: já tinha sido apagado em outro aparelho
      const auto erro = status == 410 ? std::string{} : erroDe(status);
      if (!erro.empty()) {
        kLog.warn("apagar: {}", status);
      }
      fim(erro, {});
    });
  }

} // namespace norvald::agenda
