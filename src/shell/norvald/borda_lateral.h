#pragma once

// Norvald: um fio no meio da borda esquerda de cada tela; encostar o mouse nele abre a prateleira. Feita como os cantos
// ativos deles (HotCorners): superfície estreita só para receber o ponteiro, sem empurrar janelas.

#include "core/timer_manager.h"
#include "render/scene/input_dispatcher.h"
#include "shell/wayland/layer_surface.h"
#include "wayland/wayland_seat.h"

#include <memory>
#include <vector>

class Node;
class RenderContext;
class WaylandConnection;
struct wl_output;

namespace norvald {

  class BordaLateral {
  public:
    void initialize(WaylandConnection& wayland, RenderContext* desenho);
    void onOutputChange();
    bool onPointerEvent(const PointerEvent& evento);

  private:
    struct Fio {
      wl_output* saida = nullptr;
      std::unique_ptr<LayerSurface> superficie;
      std::unique_ptr<Node> cena;
      InputDispatcher entrada;
      Timer espera;
    };
    void montar(Fio& fio);

    WaylandConnection* m_wayland = nullptr;
    RenderContext* m_desenho = nullptr;
    std::vector<std::unique_ptr<Fio>> m_fios;
  };

} // namespace norvald
