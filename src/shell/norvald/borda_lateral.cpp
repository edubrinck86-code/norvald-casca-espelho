#include "shell/norvald/borda_lateral.h"

#include "render/scene/input_area.h"
#include "shell/norvald/prateleira_painel.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"
#include "ui/controls/box.h"
#include "ui/norvald_estilo.h"
#include "wayland/wayland_connection.h"

#include <chrono>

namespace norvald {

  namespace {
    // 6 px pegam o mouse; o fio que se vê tem 3 e fica a 3 da borda
    constexpr std::uint32_t kLargura = 6;
    constexpr std::uint32_t kAltura = 240;
    constexpr std::chrono::milliseconds kEspera{120};
  } // namespace

  void BordaLateral::initialize(WaylandConnection& wayland, RenderContext* desenho) {
    m_wayland = &wayland;
    m_desenho = desenho;
  }

  void BordaLateral::onOutputChange() {
    m_fios.clear();
    if (m_wayland == nullptr) {
      return;
    }
    for (const auto& tela : m_wayland->outputs()) {
      if (!tela.done || tela.connectorName.empty()) {
        continue;
      }
      auto fio = std::make_unique<Fio>();
      fio->saida = tela.output;
      montar(*fio);
      m_fios.push_back(std::move(fio));
    }
  }

  void BordaLateral::montar(Fio& fio) {
    fio.superficie = std::make_unique<LayerSurface>(
        *m_wayland,
        LayerSurfaceConfig{
            .nameSpace = "norvald_borda_lateral",
            .layer = LayerShellLayer::Top,
            .anchor = LayerShellAnchor::Left, // só a esquerda: o compositor centraliza na vertical
            .width = kLargura,
            .height = kAltura,
            .exclusiveZone = -1,
        }
    );
    fio.superficie->initialize(fio.saida);

    Fio* p = &fio;
    auto area = ui::inputArea({
        .x = 0.0F,
        .y = 0.0F,
        .width = static_cast<float>(kLargura),
        .height = static_cast<float>(kAltura),
        .onEnter =
            [p](const InputArea::PointerData&) {
              p->espera.start(kEspera, [saida = p->saida] {
                auto& pm = PanelManager::instance();
                if (!pm.isOpenPanel(Prateleira::kPainel)) {
                  pm.openPanel(Prateleira::kPainel, PanelOpenRequest{.output = saida});
                }
              });
            },
        .onLeave = [p] { p->espera.stop(); },
    });
    area->addChild(ui::box({
        .fill = estilo::fioForte(),
        .radius = 1.5F,
        .width = 3.0F,
        .height = static_cast<float>(kAltura),
        .configure = [](Box& b) { b.setPosition(3.0F, 0.0F); },
    }));
    fio.cena = std::move(area);
    fio.entrada.setSceneRoot(fio.cena.get());
    fio.superficie->setRenderContext(m_desenho);
    fio.superficie->setSceneRoot(fio.cena.get());
    fio.superficie->requestRedraw();
  }

  bool BordaLateral::onPointerEvent(const PointerEvent& evento) {
    for (const auto& fio : m_fios) {
      if (evento.surface == nullptr || evento.surface != fio->superficie->wlSurface()) {
        continue;
      }
      const auto x = static_cast<float>(evento.sx);
      const auto y = static_cast<float>(evento.sy);
      switch (evento.type) {
      case PointerEvent::Type::Enter: fio->entrada.pointerEnter(x, y, evento.serial); break;
      case PointerEvent::Type::Leave: fio->entrada.pointerLeave(); break;
      case PointerEvent::Type::Motion: fio->entrada.pointerMotion(x, y, evento.serial); break;
      default: break;
      }
      return true;
    }
    return false;
  }

} // namespace norvald
