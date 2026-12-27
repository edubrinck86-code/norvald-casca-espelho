#include "apps/tela_app.h"

#include "apps/nucleo_app.h"
#include "core/input/keybind_matcher.h"
#include "i18n/i18n.h"
#include "render/backend/render_backend.h"
#include "render/text/system_font.h"
#include "shell/norvald/encaixe_menu.h"
#include "shell/tooltip/tooltip_manager.h"
#include "shell/wayland/background_effect_globals.h"
#include "shell/wayland/clipboard_globals.h"
#include "shell/wayland/layer_shell.h"
#include "shell/wayland/output_management_globals.h"
#include "ui/controls/input.h"
#include "ui/style.h"

#include <stdexcept>

namespace norvald::apps {

  TelaApp::TelaApp(NucleoApp& n) : nucleo(n), copia(n.chaveDoDisco) {
    // pedidos antes do connect(): os globais chegam na primeira volta
    wayland.extension<LayerShell>();
    wayland.extension<BackgroundEffectGlobals>();
    wayland.extension<ClipboardGlobals>();
    wayland.extension<OutputManagementGlobals>();
    if (!wayland.connect()) {
      throw std::runtime_error("sem compositor Wayland");
    }
    copia.setHistoryRetentionEnabled(false); // o histórico é da casca
    wayland.extension<ClipboardGlobals>().setClipboardService(&copia);
    Input::setTextClipboard(&copia);
    wayland.setTextInputService(&escrita);

    gl.initialize(wayland.display(), nucleo.config.config().shell.sharedGlContext);
    render.initialize(gl);
    texturas.initialize(gl.hasSharedContext() ? &gl : nullptr);
    if (!gl.hasSharedContext()) {
      texturas.setMakeCurrentCallback([this] { render.backend().makeCurrentNoSurface(); });
    }
    render.setAsyncTextureCache(&texturas);
    Style::setRtl(i18n::Service::instance().rtl());
    render.setTextBaseDirection(i18n::Service::instance().rtl());
    vestirLetra();

    for (const auto acao : {KeybindAction::Validate, KeybindAction::Cancel, KeybindAction::Left, KeybindAction::Right,
                            KeybindAction::Up, KeybindAction::Down, KeybindAction::TabNext, KeybindAction::TabPrevious,
                            KeybindAction::CategoryNext, KeybindAction::CategoryPrevious, KeybindAction::Copy,
                            KeybindAction::Save, KeybindAction::SelectAll, KeybindAction::Delete}) {
      KeybindMatcher::setMatcher(acao, [this, acao](std::uint32_t sym, std::uint32_t mods) {
        return nucleo.config.matchesKeybind(acao, sym, mods);
      });
    }
    Input::setValidateKeyMatcher([this](std::uint32_t sym, std::uint32_t mods) {
      return nucleo.config.matchesKeybind(KeybindAction::Validate, sym, mods);
    });
    TooltipManager::instance().initialize(wayland, &nucleo.config, &render);
    EncaixeMenu::instance().initialize(wayland, &render, &nucleo.config);
  }

  TelaApp::~TelaApp() {
    TooltipManager::instance().shutdown();
    EncaixeMenu::instance().encerrar();
    Input::setTextClipboard(nullptr);
    wayland.extension<ClipboardGlobals>().setClipboardService(nullptr);
    wayland.setTextInputService(nullptr);
  }

  void TelaApp::vestirLetra() {
    text::refreshSystemFont();
    render.setTextFontFamily(text::resolveFontFamily(nucleo.config.config().shell.fontFamily));
    render.setTextScale(nucleo.config.config().accessibility.fontScale);
  }

  std::vector<PollSource*> TelaApp::fontes() { return {&m_fonteCopia, &m_fonteTecla, &texturas}; }

} // namespace norvald::apps
