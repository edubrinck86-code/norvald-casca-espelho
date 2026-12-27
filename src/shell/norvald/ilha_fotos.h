#pragma once

// Norvald: a foto de cada janela, para a miniatura do espaço. Usa a captura do alternador deles (ToplevelThumbnailCapture).
// Cada janela é fotografada uma vez por abertura da ilha, uma de cada vez e só depois que ela terminou de abrir: a foto lê
// a janela inteira da placa de vídeo, e no meio da animação isso engasga.

#include "capture/screencopy_capture.h"
#include "core/timer_manager.h"

#include <deque>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

class CompositorPlatform;
class ToplevelThumbnailCapture;

namespace norvald::ilha {

  class Fotos {
  public:
    using Foto = std::shared_ptr<const ScreencopyImage>;

    Fotos(CompositorPlatform& plataforma, std::function<void()> chegou);
    ~Fotos();

    void abrir();
    void fechar();
    // as que estão na ilha agora; quem fechou perde a foto
    void pedir(const std::vector<std::string>& janelas);
    // a da abertura passada vale até chegar a nova
    [[nodiscard]] Foto de(const std::string& janela) const;

  private:
    void seguir();

    CompositorPlatform& m_plataforma;
    std::function<void()> m_chegou;
    std::unique_ptr<ToplevelThumbnailCapture> m_captura;
    std::unordered_map<std::string, Foto> m_fotos;
    std::unordered_set<std::string> m_pedidas; // nesta abertura
    std::deque<std::string> m_fila;
    Timer m_espera;
    bool m_aberta = false;
  };

} // namespace norvald::ilha
