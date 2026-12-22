#include "launcher/motor_provider.h"

#include "core/log.h"
#include "net/http_client.h"
#include "net/uri.h"
#include "net/url_open.h"

#include <nlohmann/json.hpp>

namespace {

  constexpr Logger kLog("motor");
  constexpr const char* kPorta = "http://127.0.0.1:8794";
  // mesma régua da busca do GNOME (08/12): 3 letras ou mais
  constexpr std::size_t kMinimo = 3;
  constexpr auto kEspera = std::chrono::milliseconds(180);

  std::string aparar(std::string_view s) {
    const auto ini = s.find_first_not_of(" \t\n");
    if (ini == std::string_view::npos) {
      return {};
    }
    const auto fim = s.find_last_not_of(" \t\n");
    return std::string(s.substr(ini, fim - ini + 1));
  }

} // namespace

MotorProvider::MotorProvider(HttpClient* http) : m_http(http) {}

MotorProvider::~MotorProvider() { *m_vivo = false; }

void MotorProvider::reset() {
  m_espera.stop();
  m_cache.clear();
  m_respondida.clear();
  m_pedida.clear();
  m_pendente.clear();
}

std::vector<LauncherResult> MotorProvider::query(std::string_view text) const {
  const std::string q = aparar(text);
  if (q.size() < kMinimo || m_http == nullptr) {
    m_espera.stop();
    return {};
  }
  if (q == m_respondida) {
    return m_cache;
  }
  m_pendente = q;
  // espera o fim da digitação para não bater na porta a cada letra
  auto vivo = std::weak_ptr<bool>(m_vivo);
  m_espera.start(kEspera, [this, vivo] {
    if (auto t = vivo.lock(); t != nullptr && *t) {
      buscar(m_pendente);
    }
  });
  return m_cache;
}

void MotorProvider::buscar(const std::string& texto) const {
  if (texto == m_pedida) {
    return;
  }
  m_pedida = texto;
  HttpRequest req;
  req.url = std::string(kPorta) + "/buscar?n=8&q=" + uri::encodeComponent(texto);
  auto vivo = std::weak_ptr<bool>(m_vivo);
  m_http->request(std::move(req), [this, vivo, texto](HttpResponse res) {
    auto t = vivo.lock();
    if (t == nullptr || !*t || texto != m_pedida) {
      return; // resposta velha: o texto já mudou
    }
    std::vector<LauncherResult> saida;
    if (!res.transportOk || res.status != 200) {
      // motor parado: não polui o lançador, só registra
      kLog.debug("porta do motor não respondeu ({})", res.status);
    } else {
      const auto lista = nlohmann::json::parse(res.body, nullptr, false);
      if (lista.is_array()) {
        int i = 0;
        for (const auto& r : lista) {
          const std::string caminho = r.value("caminho", "");
          if (caminho.empty()) {
            continue;
          }
          std::string sub = r.value("trabalho", "");
          if (const std::string trecho = r.value("trecho", ""); !trecho.empty()) {
            sub += " · " + trecho;
          }
          std::string titulo = r.value("titulo", "");
          if (titulo.empty()) {
            titulo = r.value("documento", caminho);
          }
          saida.push_back(LauncherResult{.id = caminho, .title = std::move(titulo), .subtitle = std::move(sub),
                                         .glyphName = "file-text", .score = 100.0 - i});
          ++i;
        }
      }
    }
    m_cache = std::move(saida);
    m_respondida = texto;
    if (m_aoMudar) {
      m_aoMudar();
    }
  });
}

bool MotorProvider::activate(const LauncherResult& result) {
  if (result.id.empty()) {
    return false;
  }
  return net::openFile(result.id);
}
