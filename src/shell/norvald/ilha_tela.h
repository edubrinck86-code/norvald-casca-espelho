#pragma once

// Norvald: a página Tela. O brilho é a aba deles inteira (várias telas, DDC, tudo); ao lado entram a luz noturna, o tema e
// o papel de parede, que o Noctalia já tem mas espalha por Configurações e atalhos.

#include "shell/control_center/control_center_services.h"
#include "shell/control_center/tab.h"
#include "shell/control_center/tabs/monitor_tab.h"
#include "shell/norvald/ilha_pecas.h"

class Image;
class Segmented;
class Slider;
class Toggle;

namespace norvald::ilha {

  class Tela : public Tab {
  public:
    explicit Tela(const ControlCenterServices& servicos);

    std::unique_ptr<Flex> create() override;
    std::unique_ptr<Flex> createHeaderActions() override;
    void setActive(bool active) override;
    void onClose() override;

  private:
    void doLayout(Renderer& renderer, float largura, float altura) override;
    void doUpdate(Renderer& renderer) override;

    std::unique_ptr<Flex> luz(float s);
    std::unique_ptr<Flex> tema(float s);
    void mostrarPapel(Renderer& renderer);

    ControlCenterServices m_svc;
    MonitorTab m_brilho; // a aba deles
    Flex* m_raiz = nullptr;
    Flex* m_colBrilho = nullptr;
    Flex* m_colLuz = nullptr;
    Flex* m_colTema = nullptr;
    Flex* m_lugar = nullptr;
    Cabeca m_cabBrilho;
    Cabeca m_cabLuz;
    Cabeca m_cabTema;
    Toggle* m_chaveLuz = nullptr;
    Toggle* m_chaveSempre = nullptr;
    Toggle* m_chaveCafe = nullptr;
    Slider* m_calor = nullptr;
    Segmented* m_modo = nullptr;
    Image* m_papel = nullptr;
    std::string m_papelVisto;
    bool m_acertando = false;
  };

} // namespace norvald::ilha
