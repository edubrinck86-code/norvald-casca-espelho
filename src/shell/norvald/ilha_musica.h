#pragma once

// Norvald: a página Música. O que toca é a aba deles inteira; ao lado, por onde o som sai, que antes ficava só em Som.

#include "shell/control_center/control_center_services.h"
#include "shell/control_center/tab.h"
#include "shell/control_center/tabs/media_tab.h"
#include "shell/norvald/ilha_pecas.h"

class RenderContext;
class ScrollView;
class Slider;
class WaylandConnection;

namespace norvald::ilha {

  class Musica : public Tab {
  public:
    Musica(const ControlCenterServices& servicos, WaylandConnection* wayland, RenderContext* desenho);

    std::unique_ptr<Flex> create() override;
    std::unique_ptr<Flex> createHeaderActions() override;
    void onFrameTick(float deltaMs, Renderer& renderer) override;
    void setActive(bool active) override;
    void onClose() override;
    bool dismissTransientUi() override;

  private:
    void doLayout(Renderer& renderer, float largura, float altura) override;
    void doUpdate(Renderer& renderer) override;
    void listar();

    ControlCenterServices m_svc;
    MediaTab m_tocando; // a aba deles
    Flex* m_raiz = nullptr;
    Flex* m_lugar = nullptr;
    Flex* m_colSaida = nullptr;
    ScrollView* m_lista = nullptr;
    Slider* m_volume = nullptr;
    Cabeca m_cab;
    std::string m_listado;
    bool m_acertando = false;
  };

} // namespace norvald::ilha
