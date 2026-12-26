#pragma once

// 22/12/2026: prende a janela de escolha à janela do app que pediu (xdg-foreign), para ela não se perder atrás.
// Registro próprio do Wayland: só quem escolhe arquivos usa isto, e o resto da casca não precisa saber.

#include <memory>
#include <string>

struct wl_display;
struct wl_surface;

namespace norvald {

  class JanelaMae {
  public:
    JanelaMae();
    ~JanelaMae();
    JanelaMae(const JanelaMae&) = delete;
    JanelaMae& operator=(const JanelaMae&) = delete;

    // identificador do portal: "wayland:<handle>". Vazio, X11 ou compositor sem o protocolo: não faz nada.
    void prender(wl_display* tela, wl_surface* filha, const std::string& identificador);

  private:
    struct Partes;
    std::unique_ptr<Partes> m_partes;
  };

} // namespace norvald
