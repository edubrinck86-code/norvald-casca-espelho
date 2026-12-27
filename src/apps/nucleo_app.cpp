#include "apps/nucleo_app.h"

#include "i18n/i18n.h"
#include "render/animation/motion_service.h"
#include "ui/controls/input.h"
#include "ui/style.h"

#include <cstdlib>

namespace norvald::apps {

  namespace {
    void vestir(const Config& c) {
      auto& movimento = MotionService::instance();
      movimento.setSpeed(c.shell.animation.speed);
      movimento.setEnabled(c.shell.animation.enabled);
      Style::setCornerRadiusScale(c.shell.cornerRadiusScale);
      Style::setButtonBordersEnabled(c.shell.buttonBorders);
      Style::setInputBordersEnabled(c.shell.inputBorders);
      Style::setPopupBordersEnabled(c.shell.popupBorders);
      Style::setPopupShadowsEnabled(c.shell.popupShadows);
      Style::setCardBordersEnabled(c.shell.cardBorders);
      Input::setReadlineShortcutsEnabled(c.shell.readlineShortcuts);
      Input::setPasswordMaskStyle(
          c.shell.passwordMaskStyle == PasswordMaskStyle::RandomIcons ? Input::PasswordMaskStyle::RandomIcons
                                                                      : Input::PasswordMaskStyle::CircleFilled
      );
    }
  } // namespace

  std::filesystem::path pastaDoApp(const FichaApp& ficha) {
    std::filesystem::path estado;
    if (const char* x = std::getenv("XDG_STATE_HOME"); x != nullptr && *x != '\0') {
      estado = x;
    } else if (const char* casa = std::getenv("HOME"); casa != nullptr && *casa != '\0') {
      estado = std::filesystem::path(casa) / ".local" / "state";
    }
    return estado.empty() ? estado : estado / ficha.id;
  }

  NucleoApp::NucleoApp(const FichaApp& ficha) : config(pastaDoApp(ficha)) {
    vestir(config.config());
    http.setOfflineMode(config.config().shell.offlineMode);
    i18n::Service::instance().init(config.config().shell.lang);
    tema.apply();
    config.addReloadCallback([this] {
      vestir(config.config());
      http.setOfflineMode(config.config().shell.offlineMode);
      tema.onConfigReload();
    });
  }

  NucleoApp::~NucleoApp() { tema.setChangeCallback(nullptr); }

  std::vector<PollSource*> NucleoApp::fontes() { return {&m_fonteConfig, &m_fonteHttp, &m_fonteBarramento, &segredos}; }

} // namespace norvald::apps
