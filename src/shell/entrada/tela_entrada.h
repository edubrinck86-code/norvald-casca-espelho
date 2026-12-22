#pragma once

#include "render/animation/animation_manager.h"
#include "render/scene/input_dispatcher.h"
#include "render/scene/node.h"
#include "shell/entrada/acoes_tela.h"
#include "shell/entrada/estado_tela.h"
#include "shell/lockscreen/lockscreen_relogio.h"
#include "shell/wayland/layer_surface.h"

#include <chrono>
#include <memory>
#include <string>

class Box;
class Button;
class Flex;
class Image;
class Label;
class RenderContext;
struct PointerEvent;
struct wl_output;

namespace lockscreen {
  class LockscreenChuvaNode;
}

namespace norvald::entrada {

  // A tela de entrada numa saída: fundo, chuva e relógio do bloqueio, o cartão da senha e os botões de energia.
  class TelaEntrada {
  public:
    TelaEntrada(
        WaylandConnection& wayland, RenderContext& render, wl_output* saida, AcoesTela acoes, std::string fundo
    );
    ~TelaEntrada();
    TelaEntrada(const TelaEntrada&) = delete;
    TelaEntrada& operator=(const TelaEntrada&) = delete;

    [[nodiscard]] bool abrir();
    void mostrar(const EstadoTela& estado);
    bool ponteiro(const PointerEvent& evento); // true se o evento era desta tela
    void passoChuva();                         // chamado ~30 vezes por segundo
    [[nodiscard]] bool desenhada() const noexcept { return m_desenhada; }

  private:
    void montar();
    void arrumar();

    WaylandConnection& m_wayland;
    RenderContext& m_render;
    wl_output* m_saida;
    AcoesTela m_acoes;
    std::string m_fundo;
    EstadoTela m_estado;
    AnimationManager m_animacoes; // antes da cena: os nós cancelam animações ao morrer
    Node m_raiz;
    InputDispatcher m_entrada;
    std::unique_ptr<LayerSurface> m_superficie;
    lockscreen::LockscreenRelogio m_relogio;
    lockscreen::LockscreenChuvaNode* m_chuva = nullptr;
    std::chrono::steady_clock::time_point m_ultimoPasso = std::chrono::steady_clock::now();
    Image* m_imagem = nullptr;
    Box* m_veu = nullptr;
    Flex* m_cartao = nullptr;
    Flex* m_rodape = nullptr;
    Button* m_usuario = nullptr;
    Label* m_campo = nullptr;
    Label* m_aviso = nullptr;
    Button* m_entrar = nullptr;
    Button* m_sessao = nullptr;
    Button* m_reiniciar = nullptr;
    Button* m_desligar = nullptr;
    bool m_desenhada = false;
  };

} // namespace norvald::entrada
