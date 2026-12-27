#include "shell/norvald/ilha_fotos.h"

#include "capture/toplevel_thumbnail_capture.h"
#include "compositors/compositor_platform.h"
#include "util/string_utils.h"

#include <algorithm>
#include <chrono>
#include <utility>

namespace norvald::ilha {

  namespace {
    constexpr int kLargura = 320; // folga para a tela de escala 2
    constexpr int kAlto = 200;
    constexpr std::chrono::milliseconds kDepoisDeAbrir{420};

    ext_foreign_toplevel_handle_v1* alcaDe(const CompositorPlatform& plataforma, const std::string& janela) {
      for (const auto& app : plataforma.runningAppIds()) {
        const std::string id = StringUtils::toLower(app);
        for (const auto& info : plataforma.enrichedWindowsForApp(id, id)) {
          if (info.extHandle == nullptr) {
            continue;
          }
          if ((info.exactIdentity && info.identifier == janela)
              || plataforma.compositorWindowIdForToplevelInfo(info) == janela) {
            return info.extHandle;
          }
        }
      }
      return nullptr;
    }
  } // namespace

  Fotos::Fotos(CompositorPlatform& plataforma, std::function<void()> chegou)
      : m_plataforma(plataforma), m_chegou(std::move(chegou)),
        m_captura(std::make_unique<ToplevelThumbnailCapture>(plataforma.wayland())) {}

  Fotos::~Fotos() = default;

  void Fotos::abrir() {
    m_aberta = true;
    m_espera.start(kDepoisDeAbrir, [this] { seguir(); });
  }

  void Fotos::fechar() {
    m_aberta = false;
    m_espera.stop();
    m_fila.clear();
    m_pedidas.clear();
    m_captura->cancelInFlight();
  }

  void Fotos::pedir(const std::vector<std::string>& janelas) {
    std::erase_if(m_fotos, [&](const auto& par) { return !std::ranges::contains(janelas, par.first); });
    for (const auto& j : janelas) {
      if (m_pedidas.insert(j).second) {
        m_fila.push_back(j);
      }
    }
    if (!m_espera.active()) {
      seguir();
    }
  }

  Fotos::Foto Fotos::de(const std::string& janela) const {
    const auto f = m_fotos.find(janela);
    return f != m_fotos.end() ? f->second : nullptr;
  }

  void Fotos::seguir() {
    if (!m_aberta || m_captura->busy() || !m_captura->available()) {
      return;
    }
    while (!m_fila.empty()) {
      const std::string janela = std::move(m_fila.front());
      m_fila.pop_front();
      auto* alca = alcaDe(m_plataforma, janela);
      if (alca == nullptr) {
        continue;
      }
      m_captura->capture(alca, kLargura, kAlto, [this, janela](std::optional<ScreencopyImage> foto, const std::string&) {
        if (!m_aberta) {
          return;
        }
        if (foto.has_value() && !foto->rgba.empty()) {
          m_fotos[janela] = std::make_shared<const ScreencopyImage>(std::move(*foto));
          m_chegou();
        }
        // na volta seguinte do programa, não de dentro do retorno da captura
        m_espera.start(std::chrono::milliseconds{1}, [this] { seguir(); });
      });
      return;
    }
  }

} // namespace norvald::ilha
