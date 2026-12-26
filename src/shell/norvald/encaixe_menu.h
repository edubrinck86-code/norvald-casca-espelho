#pragma once

// Norvald OS (22/12/2026, ele: "em cima de um deles não era pra ter o negócio de tela?"): o menu do ChromeOS ao parar
// no maximizar: metades, quartos e tela inteira. Uma superfície pequena por cima de tudo, sem pegar o teclado, para
// servir igual às janelas da casca e às dos outros apps (o plugin norvald-decor chama por "msg janela-encaixe").

#include "core/timer_manager.h"
#include "render/scene/input_dispatcher.h"
#include "shell/norvald/encaixe_lugares.h"
#include "shell/wayland/layer_surface.h"

#include <cstdint>
#include <memory>
#include <string>

class Button;
class ConfigService;
class Node;
class RenderContext;
class WaylandConnection;
struct PointerEvent;

namespace norvald {

  class EncaixeMenu {
  public:
    static EncaixeMenu& instance();
    EncaixeMenu(const EncaixeMenu&) = delete;
    EncaixeMenu& operator=(const EncaixeMenu&) = delete;

    void initialize(WaylandConnection& wayland, RenderContext* render, ConfigService* config);
    void encerrar(); // antes de a conexão Wayland cair

    // Janela da casca: começa a contar; se o ponteiro ficar, abre sob o botão.
    void pairou(const std::string& appId, const Button& botao);
    void saiuDoBotao();
    // Janela de outro app: o plugin já esperou; centro, topo e base do botão em px lógicos da tela dela.
    bool abrir(std::int64_t janela, int centroX, int topo, int base);
    void fechar();

    bool onPointerEvent(const PointerEvent& event);

  private:
    EncaixeMenu() = default;
    void mostrar(const encaixe::Janela& janela, int centroX, int topo, int base);
    void escolher(encaixe::Lugar lugar);
    [[nodiscard]] std::unique_ptr<Node> montar(float s, float largura, float altura);
    [[nodiscard]] float escala() const;

    WaylandConnection* m_wayland = nullptr;
    RenderContext* m_render = nullptr;
    ConfigService* m_config = nullptr;
    std::unique_ptr<LayerSurface> m_superficie;
    std::unique_ptr<Node> m_cena;
    InputDispatcher m_entrada;
    Timer m_espera;
    Timer m_folga;
    std::int64_t m_janela = -1;
  };

} // namespace norvald
