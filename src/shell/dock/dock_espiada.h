#pragma once

#include "core/timer_manager.h"
#include "shell/dock/dock_context_menu.h"
#include "shell/dock/dock_espiada_tempos.h"
#include "shell/dock/dock_items.h"

#include <cstddef>
#include <memory>

class CompositorPlatform;
class ConfigService;
class RenderContext;
struct PointerEvent;

namespace shell::dock {

  struct DockInstance;

  // Espiada do ícone do dock (v4, 21/12/2026): "para em cima espia". Mouse parado 450 ms sobre um app abre um
  // painel de vidro acima do ícone com o nome (Caslon), as janelas abertas do app e, para Arquivos/Leitor, até 4
  // recentes. O relógio mora em EspiadaTempos (testado); aqui só a cola com o Wayland e a cena.
  class DockEspiada {
  public:
    DockEspiada(CompositorPlatform& platform, ConfigService& config, RenderContext& renderContext);
    ~DockEspiada();

    DockEspiada(const DockEspiada&) = delete;
    DockEspiada& operator=(const DockEspiada&) = delete;

    void itemEntrou(DockInstance& instance, const DockItemAction& action, std::size_t indice);
    void itemMoveu();
    void itemSaiu();
    // Clique no dock (esquerdo ou direito): fecha na hora, antes de o menu ou a janela tomarem a tela.
    void clicou();
    void fechar();
    // A instância vai ser destruída: solta qualquer referência a ela.
    void instanciaSaiu(const DockInstance& instance);
    // Roteia evento do ponteiro para o painel; true se consumiu.
    bool aoEventoDoPonteiro(const PointerEvent& event);

    [[nodiscard]] bool aberta() const noexcept { return m_popup != nullptr; }

  private:
    void reagendar();
    void aoTimer();
    void abrir();
    void silenciarBalao(DockInstance& instance, bool silenciar);
    // Devolve os nomes calados pela espiada e mostra o do ícone sob o mouse.
    void devolverNome();

    CompositorPlatform& m_platform;
    ConfigService& m_config;
    RenderContext& m_renderContext;

    EspiadaTempos m_tempos;
    Timer m_timer;
    DockInstance* m_dono = nullptr; // instância do item sob o mouse / dona do painel aberto
    DockInstance* m_donoBalao = nullptr; // instância com balões silenciados
    std::size_t m_indice = 0;
    DockItemAction m_acao;
    std::unique_ptr<DockPopup> m_popup;
  };

} // namespace shell::dock
