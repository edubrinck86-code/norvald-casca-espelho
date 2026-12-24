#include "shell/norvald/encaixe_menu.h"

#include "compositors/wayfire/wayfire_pedido.h"
#include "config/config_service.h"
#include "core/deferred_call.h"
#include "core/log.h"
#include "core/ui_phase.h"
#include "render/render_context.h"
#include "shell/norvald/norvald_estilo.h"
#include "ui/builders.h"
#include "wayland/wayland_connection.h"
#include "wayland/wayland_seat.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <nlohmann/json.hpp>

namespace e = norvald::estilo;

namespace {
  constexpr Logger kLog("encaixe");
  // três telinhas de 64x42 (a proporção do Mac), respiro 16 em volta e 16 entre elas
  constexpr float kTelinhaL = 64.0F;
  constexpr float kTelinhaA = 42.0F;
  constexpr float kFresta = 3.0F;
  constexpr float kLargura = 3 * kTelinhaL + 4 * e::rBloco;
  constexpr float kAltura = kTelinhaA + 2 * e::rBloco;
  constexpr auto kIntencao = std::chrono::milliseconds(e::msIntencaoEstante);
  constexpr auto kFolga = std::chrono::milliseconds(e::msFolgaFechar);
  // aberto e o ponteiro nunca entrou (nem avisou que saiu do botão): não fica esquecido na tela
  constexpr auto kEsquecido = std::chrono::milliseconds(4000);
} // namespace

namespace norvald {

  EncaixeMenu& EncaixeMenu::instance() {
    static EncaixeMenu menu;
    return menu;
  }

  void EncaixeMenu::initialize(WaylandConnection& wayland, RenderContext* render, ConfigService* config) {
    m_wayland = &wayland;
    m_render = render;
    m_config = config;
  }

  void EncaixeMenu::encerrar() {
    fechar();
    m_wayland = nullptr;
  }

  float EncaixeMenu::escala() const {
    return m_config != nullptr ? std::max(0.1F, m_config->config().accessibility.uiScale) : 1.0F;
  }

  void EncaixeMenu::pairou(const std::string& appId, const Button& botao) {
    m_folga.stop();
    if (m_superficie != nullptr) return;
    float esq = 0, topo = 0, dir = 0, base = 0;
    Node::transformedBounds(&botao, esq, topo, dir, base);
    m_espera.start(kIntencao, [this, appId, cx = (esq + dir) / 2, topo, base] {
      const auto janelas = compositors::wayfire::pedir({{"method", "window-rules/list-views"}});
      if (!janelas.has_value()) return;
      const auto janela = encaixe::porApp(*janelas, appId);
      if (!janela.has_value()) return;
      mostrar(*janela, janela->x + static_cast<int>(std::lround(cx)), janela->y + static_cast<int>(std::lround(topo)),
              janela->y + static_cast<int>(std::lround(base)));
    });
  }

  void EncaixeMenu::saiuDoBotao() {
    m_espera.stop();
    if (m_superficie != nullptr) m_folga.start(kFolga, [this] { fechar(); });
  }

  bool EncaixeMenu::abrir(std::int64_t id, int centroX, int topo, int base) {
    const auto janelas = compositors::wayfire::pedir({{"method", "window-rules/list-views"}});
    const auto janela = janelas.has_value() ? encaixe::porId(*janelas, id) : std::nullopt;
    if (!janela.has_value()) return false;
    mostrar(*janela, centroX, topo, base);
    return m_superficie != nullptr;
  }

  void EncaixeMenu::mostrar(const encaixe::Janela& janela, int centroX, int topo, int base) {
    fechar();
    if (m_wayland == nullptr) return;
    const WaylandOutput* tela = nullptr;
    for (const auto& o : m_wayland->outputs()) {
      if (o.done && o.connectorName == janela.saida) tela = &o;
    }
    if (tela == nullptr || tela->logicalWidth <= 0) return;

    const float s = escala();
    const int largura = static_cast<int>(std::lround(kLargura * s));
    const int altura = static_cast<int>(std::lround(kAltura * s));
    const auto canto = encaixe::cantoDoMenu(centroX, topo, base, largura, altura, tela->logicalWidth,
                                            tela->logicalHeight, static_cast<int>(e::rColado),
                                            static_cast<int>(e::rGrupo));
    m_janela = janela.id;
    m_superficie = std::make_unique<LayerSurface>(
        *m_wayland,
        LayerSurfaceConfig{
            .nameSpace = "noctalia-encaixe",
            .layer = LayerShellLayer::Overlay,
            .anchor = LayerShellAnchor::Top | LayerShellAnchor::Left,
            .width = static_cast<std::uint32_t>(largura),
            .height = static_cast<std::uint32_t>(altura),
            .exclusiveZone = -1, // conta do canto da tela, por cima da topbar
            .marginTop = canto.y,
            .marginLeft = canto.x,
        }
    );
    if (!m_superficie->initialize(tela->output)) {
      kLog.warn("o menu de encaixe não abriu em {}", janela.saida);
      m_superficie.reset();
      return;
    }
    m_cena = montar(s, static_cast<float>(largura), static_cast<float>(altura));
    m_entrada.setSceneRoot(m_cena.get());
    m_superficie->setRenderContext(m_render);
    m_superficie->setSceneRoot(m_cena.get());
    m_superficie->setPrepareFrameCallback([this](bool, bool) {
      if (m_render == nullptr || m_superficie == nullptr || m_cena == nullptr) return;
      m_render->makeCurrent(m_superficie->renderTarget());
      UiPhaseScope fase(UiPhase::Layout);
      m_cena->layout(m_superficie->renderTarget().renderer());
    });
    m_superficie->requestLayout();
    m_folga.start(kEsquecido, [this] { fechar(); });
  }

  std::unique_ptr<Node> EncaixeMenu::montar(float s, float largura, float altura) {
    using encaixe::Lugar;
    auto raiz = ui::node({});
    raiz->setSize(largura, altura);
    // menu é camada por cima: vidro de painel e o aro único
    raiz->addChild(ui::box({.fill = e::vidro(), .border = e::aro(), .borderWidth = 1.0F,
                            .radius = e::raioFlutuante * s, .width = largura, .height = altura}));

    Button::ButtonPalette p;
    p.borderWidth = 0.0F;
    p.normal = {.bg = e::fio(0.18F, 0.16F), .border = e::transparente(), .label = e::tinta()};
    p.hover = {.bg = e::destaque(), .border = e::transparente(), .label = e::sobreDestaque()};
    p.pressed = {.bg = e::destaque(0.75F), .border = e::transparente(), .label = e::sobreDestaque()};

    // cada telinha reparte-se em colunas e linhas; a zona é o próprio botão
    const auto zona = [&](int telinha, int coluna, int colunas, int linha, int linhas, Lugar lugar) {
      const float l = (kTelinhaL - kFresta * static_cast<float>(colunas - 1)) / static_cast<float>(colunas);
      const float a = (kTelinhaA - kFresta * static_cast<float>(linhas - 1)) / static_cast<float>(linhas);
      auto b = ui::button({.customPalette = p, .minWidth = l * s, .padding = 0.0F, .radius = 4 * s, .width = l * s,
                           .height = a * s, .onClick = [this, lugar] { escolher(lugar); }});
      b->setPosition((e::rBloco + static_cast<float>(telinha) * (kTelinhaL + e::rBloco)
                      + static_cast<float>(coluna) * (l + kFresta)) * s,
                     (e::rBloco + static_cast<float>(linha) * (a + kFresta)) * s);
      raiz->addChild(std::move(b));
    };
    zona(0, 0, 2, 0, 1, Lugar::Esquerda);
    zona(0, 1, 2, 0, 1, Lugar::Direita);
    zona(1, 0, 2, 0, 2, Lugar::CimaEsquerda);
    zona(1, 1, 2, 0, 2, Lugar::CimaDireita);
    zona(1, 0, 2, 1, 2, Lugar::BaixoEsquerda);
    zona(1, 1, 2, 1, 2, Lugar::BaixoDireita);
    zona(2, 0, 1, 0, 1, Lugar::Inteira);
    return raiz;
  }

  void EncaixeMenu::escolher(encaixe::Lugar lugar) {
    const std::int64_t id = m_janela;
    // o clique ainda está dentro da cena: fechar destruiria o botão que o chamou
    DeferredCall::callLater([this, id, lugar] {
      fechar();
      const auto r = compositors::wayfire::pedir({{"method", encaixe::metodo(lugar)}, {"data", {{"view_id", id}}}});
      if (!r.has_value() || r->contains("error")) {
        kLog.warn("o Wayfire não encaixou a janela {}: {}", id, r.has_value() ? r->dump() : "sem resposta");
        return;
      }
      (void)compositors::wayfire::pedir({{"method", "window-rules/focus-view"}, {"data", {{"id", id}}}});
    });
  }

  void EncaixeMenu::fechar() {
    m_espera.stop();
    m_folga.stop();
    m_entrada.setSceneRoot(nullptr);
    m_superficie.reset();
    m_cena.reset();
    m_janela = -1;
  }

  bool EncaixeMenu::onPointerEvent(const PointerEvent& event) {
    if (m_superficie == nullptr || event.surface == nullptr || event.surface != m_superficie->wlSurface()) {
      return false;
    }
    const auto x = static_cast<float>(event.sx);
    const auto y = static_cast<float>(event.sy);
    switch (event.type) {
    case PointerEvent::Type::Enter:
      m_folga.stop();
      m_entrada.pointerEnter(x, y, event.serial);
      break;
    case PointerEvent::Type::Leave:
      m_entrada.pointerLeave();
      m_folga.start(kFolga, [this] { fechar(); });
      break;
    case PointerEvent::Type::Motion:
      m_entrada.pointerMotion(x, y, event.serial);
      break;
    case PointerEvent::Type::Button:
      m_entrada.pointerButton(x, y, event.button, event.pressed, event.serial, event.time, event.touch);
      break;
    case PointerEvent::Type::Axis:
      break;
    }
    if (m_superficie != nullptr && m_cena != nullptr && (m_cena->paintDirty() || m_cena->layoutDirty())) {
      if (m_cena->layoutDirty()) {
        m_superficie->requestLayout();
      } else {
        m_superficie->requestRedraw();
      }
    }
    return true;
  }

} // namespace norvald
