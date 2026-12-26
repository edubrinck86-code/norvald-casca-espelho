#pragma once

#include "render/animation/animation_manager.h"
#include "render/scene/input_dispatcher.h"
#include "render/scene/node.h"
#include "shell/entrada/acoes_tela.h"
#include "shell/entrada/estado_tela.h"
#include "shell/entrada/sinais_maquina.h"
#include "shell/wayland/layer_surface.h"

#include <memory>
#include <string>

class Box;
class Button;
class Flex;
class Glyph;
class Image;
class Label;
class RenderContext;
struct PointerEvent;
struct wl_output;

namespace norvald::entrada {

  // A tela de entrada numa saída, no arranjo do ChromeOS (pedido dele, 24/12): retrato, nome e senha no meio, energia
  // embaixo à esquerda, data e sinais embaixo à direita. Sem chuva e sem relógio grande, que ficam no bloqueio.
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
    void conferirSinais(const SinaisMaquina& sinais); // só redesenha se algo mudou
    [[nodiscard]] bool desenhada() const noexcept { return m_desenhada; }

  private:
    void montar();
    void montarCentro();
    void montarRodape();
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
    SinaisMaquina m_sinais = SinaisMaquina::ler();
    std::string m_horaVista;
    Image* m_imagem = nullptr;
    Flex* m_centro = nullptr;
    Flex* m_acoesRodape = nullptr;
    Flex* m_sinaisRodape = nullptr;
    Label* m_letra = nullptr;
    Label* m_nome = nullptr;
    Button* m_trocar = nullptr;
    Button* m_olho = nullptr;
    Label* m_data = nullptr;
    Label* m_hora = nullptr;
    Glyph* m_wifi = nullptr;
    Glyph* m_bateria = nullptr;
    Label* m_campo = nullptr;
    Flex* m_cartaoAviso = nullptr;
    Label* m_aviso = nullptr;
    Button* m_entrar = nullptr;
    Button* m_sessao = nullptr;
    Button* m_reiniciar = nullptr;
    Button* m_desligar = nullptr;
    bool m_desenhada = false;
  };

} // namespace norvald::entrada
