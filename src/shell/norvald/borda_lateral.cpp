#include "shell/norvald/borda_lateral.h"

#include "shell/norvald/norvald_estilo.h"
#include "render/scene/input_area.h"
#include "shell/norvald/prateleira_arrasto.h"
#include "shell/norvald/prateleira_dnd.h"
#include "shell/norvald/prateleira_lista.h"
#include "shell/norvald/prateleira_transito.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"
#include "wayland/wayland_connection.h"

#include <chrono>

namespace {
  // superfície de 6 px (o fio de 3 px fica a 3 px da borda, como left:3px no protótipo) e 240 de altura (~22vh)
  constexpr std::uint32_t kLargura = 6;
  constexpr std::uint32_t kAltura = 240;
} // namespace

namespace norvald {

  BordaLateral::~BordaLateral() { limparArrasto(); m_fios.clear(); }

  void BordaLateral::initialize(WaylandConnection& wayland, RenderContext* renderContext) {
    m_wayland = &wayland;
    m_render = renderContext;
  }

  void BordaLateral::onOutputChange() {
    limparArrasto();
    m_fios.clear();
    if (m_wayland == nullptr) {
      return;
    }
    for (const auto& out : m_wayland->outputs()) {
      if (!out.done || out.connectorName.empty()) {
        continue;
      }
      auto fio = std::make_unique<Fio>();
      fio->output = out.output;
      montar(*fio);
      registrarArrasto(*fio);
      m_fios.push_back(std::move(fio));
    }
  }

  void BordaLateral::iniciarArrasto(wl_data_device_manager* gerente) {
    if (m_wayland == nullptr || gerente == nullptr) {
      return;
    }
    PrateleiraDnd::instance().iniciar(m_wayland->display(), gerente, m_wayland->seat());
    m_arrastoLigado = true;
    for (auto& fio : m_fios) {
      registrarArrasto(*fio);
    }
  }

  void BordaLateral::limparArrasto() {
    for (auto& fio : m_fios) {
      if (fio->surface) {
        PrateleiraDnd::instance().removerAlvo(fio->surface->wlSurface());
      }
    }
  }

  // Arrasto de arquivo que chega na borda: a prateleira sai com os destinos. Se o arrasto sai da borda e não entra
  // na prateleira em 600 ms (soltou fora, Esc), recolhe. Soltar na própria borda guarda os arquivos.
  void BordaLateral::registrarArrasto(Fio& fio) {
    if (!m_arrastoLigado || !fio.surface) {
      return;
    }
    wl_output* saida = fio.output;
    Fio* p = &fio;
    PrateleiraDnd::Alvo alvo;
    alvo.aoEntrar = [p, saida] {
      p->espera.stop();
      auto& pm = PanelManager::instance();
      if (!pm.isOpenPanel("prateleira")) {
        pm.openPanel("prateleira", PanelOpenRequest{.output = saida, .context = "arrastando"});
      }
    };
    alvo.aoSair = [p] {
      p->espera.start(std::chrono::milliseconds(600), [] {
        if (!arrastoNoPainel()) {
          PanelManager::instance().closePanelById("prateleira");
        }
      });
    };
    alvo.aoSoltar = [p](const std::string& texto, float, float) {
      p->espera.stop();
      for (const auto& c : caminhosDoTexto(texto)) {
        PrateleiraLista::guardar(c);
      }
      if (auto& g = prateleira::ganchoPrateleira(); g) g(true);
    };
    PrateleiraDnd::instance().registrarAlvo(fio.surface->wlSurface(), std::move(alvo));
  }

  void BordaLateral::montar(Fio& fio) {
    LayerSurfaceConfig cfg{
        .nameSpace = "norvald_borda_lateral",
        .layer = LayerShellLayer::Top,
        .anchor = LayerShellAnchor::Left, // só a esquerda: o labwc centraliza na vertical
        .width = kLargura,
        .height = kAltura,
        .exclusiveZone = -1,
    };
    fio.surface = std::make_unique<LayerSurface>(*m_wayland, cfg);
    fio.surface->initialize(fio.output);

    auto area = ui::inputArea({});
    area->setPosition(0, 0);
    area->setSize(static_cast<float>(kLargura), static_cast<float>(kAltura));
    // #fio: rgba(223,236,193,.7), raio 2
    area->addChild(ui::box({.fill = norvald::estilo::porModo(rgba(223.0F / 255.0F, 236.0F / 255.0F, 193.0F / 255.0F, 0.7F),
                                                      norvald::estilo::rgb(0x1f4029, 0.7F)),
                            .radius = 2.0F,
                            .width = 3.0F,
                            .height = static_cast<float>(kAltura),
                            .configure = [](Box& b) { b.setPosition(3.0F, 0.0F); }}));
    wl_output* saida = fio.output;
    Fio* p = &fio;
    area->setOnEnter([p, saida](const InputArea::PointerData&) {
      p->espera.start(std::chrono::milliseconds(120), [saida] {
        auto& pm = PanelManager::instance();
        if (!pm.isOpenPanel("prateleira")) {
          pm.openPanel("prateleira", PanelOpenRequest{.output = saida});
        }
      });
    });
    area->setOnLeave([p] { p->espera.stop(); });

    fio.cena = std::move(area);
    fio.entrada.setSceneRoot(fio.cena.get());
    fio.surface->setRenderContext(m_render);
    fio.surface->setSceneRoot(fio.cena.get());
    fio.surface->requestRedraw();
  }

  bool BordaLateral::onPointerEvent(const PointerEvent& event) {
    if (event.surface == nullptr) {
      return false;
    }
    for (const auto& fio : m_fios) {
      if (!fio->surface || event.surface != fio->surface->wlSurface()) {
        continue;
      }
      const auto x = static_cast<float>(event.sx);
      const auto y = static_cast<float>(event.sy);
      switch (event.type) {
      case PointerEvent::Type::Enter:
        fio->entrada.pointerEnter(x, y, event.serial);
        return true;
      case PointerEvent::Type::Leave:
        fio->entrada.pointerLeave();
        return true;
      case PointerEvent::Type::Motion:
        fio->entrada.pointerMotion(x, y, event.serial);
        return true;
      case PointerEvent::Type::Button:
        return fio->entrada.pointerButton(x, y, event.button, event.pressed, event.serial, event.time, event.touch);
      case PointerEvent::Type::Axis:
        return true;
      }
      return false;
    }
    return false;
  }

} // namespace norvald
