#pragma once

// Norvald OS (14/12/2026): o #fio do protótipo: uma linha clara de 3 px no meio da borda esquerda de cada tela.
// Encostar o mouse nela abre a prateleira rápida naquela tela. Feita como os cantos ativos (HotCorners): uma
// superfície estreita só para receber o ponteiro, sem empurrar janelas (exclusiveZone -1).

#include "core/timer_manager.h"
#include "render/scene/input_dispatcher.h"
#include "shell/wayland/layer_surface.h"
#include "wayland/wayland_seat.h"

#include <memory>
#include <vector>

class RenderContext;
class WaylandConnection;
class Node;
struct wl_output;
struct wl_data_device_manager;

namespace norvald {

  class BordaLateral {
  public:
    BordaLateral() = default;
    ~BordaLateral();

    BordaLateral(const BordaLateral&) = delete;
    BordaLateral& operator=(const BordaLateral&) = delete;

    void initialize(WaylandConnection& wayland, RenderContext* renderContext);
    void onOutputChange();
    bool onPointerEvent(const PointerEvent& event);
    // 21/12 (v4): com o global do wl_data_device_manager, arrastar um arquivo até a borda também abre a prateleira,
    // já com os destinos (Mandar ao motor, Converter, Abrir com…). Sem isto a borda só reage ao mouse.
    void iniciarArrasto(wl_data_device_manager* gerente);

  private:
    struct Fio {
      wl_output* output = nullptr;
      std::unique_ptr<LayerSurface> surface;
      std::unique_ptr<Node> cena;
      InputDispatcher entrada;
      Timer espera;
    };

    void montar(Fio& fio);
    void registrarArrasto(Fio& fio);
    void limparArrasto();

    WaylandConnection* m_wayland = nullptr;
    RenderContext* m_render = nullptr;
    std::vector<std::unique_ptr<Fio>> m_fios;
    bool m_arrastoLigado = false;
  };

} // namespace norvald
