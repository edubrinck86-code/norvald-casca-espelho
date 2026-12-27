#pragma once

// O Cofre numa janela própria: as mesmas abas que ele tem na Central, com a barra e os botões das outras janelas.

#include "render/animation/animation_manager.h"
#include "render/scene/input_dispatcher.h"
#include "render/scene/node.h"
#include "shell/norvald/central_pagina_chaves.h"
#include "shell/norvald/central_pagina_cofre.h"
#include "shell/norvald/contas_estado.h"
#include "shell/norvald/contas_online.h"
#include "shell/norvald/janela_bordas.h"
#include "ui/controls/scroll_view.h"
#include "wayland/toplevel_surface.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

class ConfigService;
class Flex;
class InputArea;
struct KeyboardEvent;
struct PointerEvent;
struct wl_surface;

namespace norvald::apps {

  struct TelaApp;

  class JanelaCofre {
  public:
    JanelaCofre(ConfigService& config, ContasOnline& contas);
    ~JanelaCofre();
    JanelaCofre(const JanelaCofre&) = delete;
    JanelaCofre& operator=(const JanelaCofre&) = delete;

    void ligarTela(TelaApp& tela);
    // aba: chave, senha, app, historico, contas ou sistema; vazia = onde estava
    void abrir(const std::string& aba);
    void fechar();
    [[nodiscard]] bool aberta() const noexcept { return m_superficie != nullptr && m_superficie->isRunning(); }
    [[nodiscard]] wl_surface* superficie() const noexcept { return aberta() ? m_superficie->wlSurface() : nullptr; }
    void repintar();
    void refazer();

    bool ponteiro(const PointerEvent& evento);
    void tecla(const KeyboardEvent& evento);

  private:
    void irPara(const std::string& aba);
    void preencher();
    void desenhar();
    void montar(float largura, float altura);
    void destruir();
    void pintar();
    void lerContas();
    void largarFoco(const Node* dentroDe);
    [[nodiscard]] float escala() const;

    ConfigService& m_config;
    ContasOnline& m_servicoContas;
    TelaApp* m_tela = nullptr;

    ChavesPagina m_chaves;
    CofrePagina m_sistema;
    std::vector<ContaOnline> m_contas;
    bool m_contasProntas = false;
    ContasEstado m_contasEstado;
    std::string m_aba = "chave";

    AnimationManager m_animacoes;
    std::unique_ptr<Node> m_cena;
    std::unique_ptr<ToplevelSurface> m_superficie;
    BordasDaJanela m_bordas;
    InputDispatcher m_entrada;
    bool m_ponteiroDentro = false;
    bool m_sujo = true;
    Flex* m_raiz = nullptr;
    Flex* m_abas = nullptr;
    Flex* m_pagina = nullptr;
    ScrollViewState m_rolagem;
    std::shared_ptr<bool> m_vivo = std::make_shared<bool>(true);
  };

} // namespace norvald::apps
