#pragma once

#include "render/core/async_texture_cache.h"
#include "render/gl_shared_context.h"
#include "render/render_context.h"
#include "shell/wayland/clipboard_poll_source.h"
#include "shell/wayland/clipboard_service.h"
#include "wayland/key_repeat_poll_source.h"
#include "wayland/text_input_service.h"
#include "wayland/wayland_connection.h"

#include <vector>

class PollSource;

namespace norvald::apps {

  struct NucleoApp;

  // Wayland, GL, letra, área de transferência e acentos: o que uma janela precisa para existir.
  struct TelaApp {
    explicit TelaApp(NucleoApp& nucleo); // lança se não houver compositor
    ~TelaApp();
    TelaApp(const TelaApp&) = delete;
    TelaApp& operator=(const TelaApp&) = delete;

    [[nodiscard]] std::vector<PollSource*> fontes();
    void vestirLetra();

    NucleoApp& nucleo;
    WaylandConnection wayland;
    ClipboardService copia;
    TextInputService escrita;
    GlSharedContext gl;
    RenderContext render;
    AsyncTextureCache texturas;

  private:
    ClipboardPollSource m_fonteCopia{copia};
    KeyRepeatPollSource m_fonteTecla{wayland};
  };

} // namespace norvald::apps
