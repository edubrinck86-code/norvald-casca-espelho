#include "shell/norvald/motor_eventos.h"

#include "core/log.h"
#include "notification/notifications.h"

#include <algorithm>
#include <nlohmann/json.hpp>

namespace norvald {

  namespace {
    constexpr Logger kLog("motor-eventos");
    constexpr const char* kUrl = "http://127.0.0.1:8794/eventos";
    constexpr auto kJanela = std::chrono::milliseconds(8000); // um aviso por trabalho a cada 8 s
    constexpr auto kPausaMinima = std::chrono::milliseconds(2000);
    constexpr auto kPausaMaxima = std::chrono::milliseconds(60000);
    constexpr const char* kApp = "Motor";

    std::string nome(const std::string& caminho) {
      const auto barra = caminho.find_last_of('/');
      return barra == std::string::npos ? caminho : caminho.substr(barra + 1);
    }
  } // namespace

  MotorEventos::MotorEventos(HttpClient& http) : m_http(http) {}

  MotorEventos::~MotorEventos() {
    *m_vivo = false;
    if (m_fluxo.has_value()) {
      m_http.cancelStream(*m_fluxo);
    }
  }

  void MotorEventos::iniciar() { ligar(); }

  void MotorEventos::religar() {
    if (m_fluxo.has_value()) {
      m_http.cancelStream(*m_fluxo);
      m_fluxo.reset();
    }
    m_religar.stop();
    m_pausa = kPausaMinima;
    ligar();
  }

  void MotorEventos::ligar() {
    m_buffer.clear();
    HttpRequest req;
    req.url = kUrl;
    req.headers = {"Accept: text/event-stream"};
    auto vivo = std::weak_ptr<bool>(m_vivo);
    m_fluxo = m_http.startStream(
        std::move(req),
        [this, vivo](std::string_view pedaco) {
          if (auto t = vivo.lock(); t != nullptr && *t) {
            m_pausa = kPausaMinima;
            receber(pedaco);
          }
        },
        [this, vivo](HttpStreamResult /*fim*/) {
          // motor reiniciou ou ainda não subiu: tenta de novo com pausa crescente (até 1 min)
          if (auto t = vivo.lock(); t != nullptr && *t) {
            m_fluxo.reset();
            agendarReligar();
          }
        }
    );
  }

  void MotorEventos::agendarReligar() {
    const auto pausa = m_pausa;
    m_pausa = std::min(m_pausa * 2, kPausaMaxima);
    auto vivo = std::weak_ptr<bool>(m_vivo);
    m_religar.start(pausa, [this, vivo] {
      if (auto t = vivo.lock(); t != nullptr && *t && !m_fluxo.has_value()) {
        ligar();
      }
    });
  }

  void MotorEventos::receber(std::string_view pedaco) {
    // o fluxo chega em pedaços que podem cortar uma linha no meio
    m_buffer.append(pedaco);
    std::size_t fim;
    while ((fim = m_buffer.find('\n')) != std::string::npos) {
      std::string linha = m_buffer.substr(0, fim);
      m_buffer.erase(0, fim + 1);
      if (!linha.empty() && linha.back() == '\r') {
        linha.pop_back();
      }
      if (linha.starts_with("data: ")) {
        evento(std::string_view(linha).substr(6));
      }
    }
  }

  void MotorEventos::evento(std::string_view json) {
    const auto e = nlohmann::json::parse(json, nullptr, false);
    if (!e.is_object() || !e.contains("trabalho")) {
      return;
    }
    const std::string trabalho = e.value("trabalho", "");
    const std::string tipo = e.value("evento", "");
    const std::string caminho = e.value("caminho", "");
    if (tipo == "documento_entrou" || tipo == "documento_mudou") {
      auto& p = m_pendentes[trabalho];
      if (p.primeiro.empty()) {
        p.primeiro = nome(caminho);
      }
      (tipo == "documento_entrou" ? p.entrou : p.mudou) += 1;
    } else if (tipo == "documento_caiu") {
      auto& c = m_caidos[trabalho];
      if (c.primeiro.empty()) {
        c.primeiro = nome(caminho);
      }
      c.n += 1;
    } else {
      return;
    }
    if (!m_janela.active()) {
      auto vivo = std::weak_ptr<bool>(m_vivo);
      m_janela.start(kJanela, [this, vivo] {
        if (auto t = vivo.lock(); t != nullptr && *t) {
          despejar();
        }
      });
    }
  }

  void MotorEventos::avisar(const std::string& trabalho, const std::string& texto) {
    auto* m = notify::instance();
    if (m == nullptr || texto.empty()) {
      return;
    }
    auto& u = m_ultimos[trabalho];
    const auto agora = std::chrono::steady_clock::now();
    if (u.texto == texto && agora - u.quando < std::chrono::minutes(10)) {
      return; // o mesmo aviso de novo (o motor relê o trabalho): não repete
    }
    NotificationRequest req;
    req.replacesId = u.id; // ainda na tela: troca o texto no lugar em vez de empilhar outro
    req.appName = kApp;
    req.summary = trabalho;
    req.body = texto;
    req.origin = NotificationOrigin::Internal;
    u.id = m->addOrReplace(std::move(req));
    u.texto = texto;
    u.quando = agora;
  }

  void MotorEventos::despejar() {
    for (const auto& [trabalho, p] : m_pendentes) {
      std::string texto;
      if (p.entrou > 0) {
        texto = p.entrou == 1 ? "chegou " + p.primeiro : std::to_string(p.entrou) + " documentos novos";
      }
      if (p.mudou > 0) {
        if (!texto.empty()) {
          texto += " · ";
        }
        texto += p.mudou == 1 ? "1 documento mudou" : std::to_string(p.mudou) + " documentos mudaram";
      }
      avisar(trabalho, texto);
    }
    // 14/12: falha de leitura saía como urgente, que não expira; com vários trabalhos os avisos ficavam empilhados
    for (const auto& [trabalho, c] : m_caidos) {
      avisar(trabalho, c.n == 1 ? "não consegui ler " + c.primeiro : std::to_string(c.n) + " documentos não foram lidos");
    }
    m_pendentes.clear();
    m_caidos.clear();
    kLog.debug("avisos do motor despejados");
  }

} // namespace norvald
