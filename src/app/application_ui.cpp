#include "shell/norvald/cofre_cliente.h"
#include "shell/norvald/encaixe_menu.h"
#include "shell/norvald/agenda_abrir.h"
#include "shell/norvald/contas_abrir.h"
#include "shell/norvald/ilha_panel.h"
#include "shell/session/confirma_sessao_panel.h"
#include "app/main_loop.h"
#include "application.h"
#include "application_internal.h"
#include "compositors/compositor_detect.h"
#include "config/config_types.h"
#include "core/deferred_call.h"
#include "core/log.h"
#include "dbus/idle/screensaver_service.h"
#include "dbus/portal/seletor_portal.h"
#include "dbus/logind/logind_service.h"
#include "dbus/notification/kde_notification_client.h"
#include "dbus/notification/notification_service.h"
#include "debug/debug_service.h"
#include "i18n/i18n.h"
#include "i18n/i18n_service.h"
#include "launcher/app_provider.h"
#include "launcher/dmenu_provider.h"
#include "launcher/emoji_provider.h"
#include "launcher/math_provider.h"
#include "launcher/motor_provider.h"
#include "launcher/panel_provider.h"
#include "launcher/plugin_launcher_provider.h"
#include "launcher/session_provider.h"
#include "launcher/wallpaper_provider.h"
#include "launcher/window_provider.h"
#include "notification/notifications.h"
#include "pipewire/pipewire_service.h"
#include "pipewire/pipewire_spectrum.h"
#include "render/backend/render_backend.h"
#include "render/text/font_weight_catalog.h"
#include "render/text/system_font.h"
#include "scripting/plugin_ipc.h"
#include "scripting/plugin_runtime_context.h"
#include "shell/clipboard/clipboard_panel.h"
#include "shell/clipboard/clipboard_paste.h"
#include "shell/control_center/control_center_panel.h"
#include "shell/norvald/prateleira_acoes.h"
#include "shell/norvald/prateleira_lista.h"
#include "shell/norvald/apps_panel.h"
#include "shell/norvald/colinha_panel.h"
#include "shell/norvald/lancador_panel.h"
#include "shell/norvald/central_panel.h"
#include "shell/norvald/papel_do_dia.h"
#include "shell/norvald/espacos_panel.h"
#include "shell/norvald/prateleira_panel.h"
#include "shell/norvald/meio_panel.h"
#include "shell/norvald/menu_sistema_panel.h"
#include "shell/norvald/rapido_panel.h"
#include "shell/dialog_popup_settings.h"
#include "shell/dialogs/color_picker_dialog.h"
#include "shell/dialogs/file_dialog.h"
#include "shell/dialogs/glyph_picker_dialog.h"
#include "shell/greeter/greeter_appearance_sync.h"
#include "shell/launcher/launcher_panel.h"
#include "shell/panel/plugin_panel.h"
#include "shell/polkit/polkit_panel.h"
#include "system/app_identity.h"
#include "system/desktop_entry_launch.h"
#include "shell/session/session_ipc.h"
#include "shell/session/session_panel.h"
#include "shell/setup_wizard/setup_wizard_panel.h"
#include "shell/test/test_panel.h"
#include "shell/tooltip/tooltip_manager.h"
#include "shell/tray/tray_drawer_panel.h"
#include "shell/wallpaper/panel/wallpaper_panel.h"
#include "shell/wallpaper/wallpaper_paths.h"
#include "shell/wayland/foreign_toplevels.h"
#include "shell/wayland/shell_globals.h"
#include "system/brightness_service.h"
#include "system/easyeffects_service.h"
#include "ui/app_icon_colorization.h"
#include "ui/controls/context_menu_popup.h"
#include "ui/style.h"
#include "util/string_utils.h"

#include <thread>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <optional>
#include <string_view>
#include <utility>

namespace {
  constexpr Logger kLog("app");

  bool overviewTypeToLaunchEnabled(const ConfigService& configService) {
    if (compositors::isUmbriel()) {
      return configService.config().shell.umbrielOverviewTypeToLaunchEnabled;
    }

    if (compositors::isNiri()) {
      return configService.config().shell.niriOverviewTypeToLaunchEnabled;
    }
    return false;
  }
} // namespace

void Application::initUi() {
  initUiRenderSurfacesAndSettings();
  initLockScreenAndSession();
  initInputDispatch();
  initPanelManagerAndPanels();
  initNotificationAndOsd();
  initBarDockAndLayout();
  initWidgetControllersAndCallbacks();
  // Wiring is complete and outputs are enumerated; build every per-output layer
  // surface once in canonical order. initialize() above only wired dependencies.
  reconcileOutputSurfaces();
}

void Application::initUiRenderSurfacesAndSettings() {

  m_renderContext.initialize(m_glShared);
  m_renderContext.setAsyncTextureCache(&m_asyncTextureCache);
  m_glShared.setGraphicsResetCallback([this](RenderGraphicsResetStatus status) { onGraphicsReset(status); });
  if (!m_glShared.hasSharedContext()) {
    m_asyncTextureCache.setMakeCurrentCallback([this] { m_renderContext.backend().makeCurrentNoSurface(); });
  }
  syncShellFont();
  Style::setRtl(i18n::Service::instance().rtl());
  m_renderContext.setTextBaseDirection(i18n::Service::instance().rtl());
  m_wallpaper.initialize(m_wayland, &m_configService, &m_renderContext, &m_sharedTextureCache, &m_themeService);
  m_backdrop.initialize(m_wayland, &m_configService, &m_sharedTextureCache, &m_glShared);
  m_settingsWindow.initialize(
      m_wayland, &m_configService, &m_renderContext, &m_dependencyService, m_upowerService.get(), &m_idleManager,
      &m_idleInhibitor, &m_compositorPlatform, m_accountsService.get()
  );
  m_settingsWindow.setPluginManager(&m_pluginManager);
  m_settingsWindow.setPluginRecommendations(&m_pluginRecommendations);
  m_settingsWindow.setIpcService(&m_ipcService);
  m_settingsWindow.setAsyncTextureCache(&m_asyncTextureCache);
  m_settingsWindow.setOpenDesktopWidgetEditor([this] {
    if (m_lockscreenWidgetsController.isEditing()) {
      m_lockscreenWidgetsController.exitEdit();
    }
    const bool wasEditing = m_desktopWidgetsController.isEditing();
    m_desktopWidgetsController.toggleEdit();
    if (!wasEditing && m_desktopWidgetsController.isEditing()) {
      notify::info(
          "Noctalia", i18n::tr("notifications.internal.desktop-widgets-editor"),
          i18n::tr("notifications.internal.desktop-widgets-editor-enabled")
      );
    }
  });
  m_settingsWindow.setOpenLockscreenWidgetEditor([this] {
    if (!m_configService.isLockScreenEnabled()) {
      return;
    }
    if (m_lockScreen.isActive()) {
      notify::info(
          "Noctalia", i18n::tr("notifications.internal.lockscreen-widgets-editor"),
          i18n::tr("notifications.internal.lockscreen-widgets-editor-blocked-locked")
      );
      return;
    }
    if (m_desktopWidgetsController.isEditing()) {
      m_desktopWidgetsController.exitEdit();
    }
    const bool wasEditing = m_lockscreenWidgetsController.isEditing();
    m_lockscreenWidgetsController.toggleEdit();
    if (!wasEditing && m_lockscreenWidgetsController.isEditing()) {
      notify::info(
          "Noctalia", i18n::tr("notifications.internal.lockscreen-widgets-editor"),
          i18n::tr("notifications.internal.lockscreen-widgets-editor-enabled")
      );
    }
  });
  m_settingsWindow.setSyncGreeterAppearance([this] { performGreeterSync(); });
  m_settingsWindow.setSaveWallpaperPaletteAsCustom([this] {
    std::string paletteName;
    std::string error;
    if (!m_themeService.saveWallpaperPaletteAsCustom(&paletteName, &error)) {
      m_settingsWindow.markSettingsWriteError(
          error.empty() ? i18n::tr("settings.errors.export-wallpaper-palette") : std::move(error)
      );
      return;
    }
    m_settingsWindow.onExternalOptionsChanged();
    m_settingsWindow.markSettingsWriteSuccess(true);
    notify::info(
        "Noctalia", i18n::tr("notifications.internal.wallpaper-palette-export"),
        i18n::tr("notifications.internal.wallpaper-palette-export-success", "name", paletteName)
    );
  });
}

// Norvald OS (22/12/2026): abre de novo um app que estava aberto na sessão passada. Sem atalho conhecido, não abre.
void Application::abrirDaSessao(const std::string& app) {
  const auto entrada = app_identity::findDesktopEntryExact(app, desktopEntries());
  if (!entrada.has_value() || entrada->exec.empty()) {
    return;
  }
  const char* casa = std::getenv("HOME");
  std::ifstream ini(std::string(casa != nullptr ? casa : "") + "/.config/wayfire.ini");
  const std::string texto{std::istreambuf_iterator<char>(ini), {}};
  if (norvald::sessao::jaNaPartida(entrada->exec, texto)) {
    return;
  }
  abrirApp(*entrada);
}

void Application::abrirApp(const DesktopEntry& app) {
  const auto& shell = m_configService.config().shell;
  (void)desktop_entry_launch::launchEntry(
      app, {.runAsSystemdService = shell.launchAppsAsSystemdServices, .customCommand = shell.launchAppsCustomCommand,
            .dbusActivatable = app.dbusActivatable, .dbusAppId = app.id}
  );
}

void Application::performGreeterSync(bool quiet) {
  if (!greeter::appearanceSyncAvailable(m_configService.config().shell.greeterSync)) {
    return;
  }

  const std::uint64_t generation = m_greeterSyncGeneration + 1;

  const auto complete = [this, generation, quiet](bool success) {
    DeferredCall::callLater([this, generation, quiet, success] {
      if (generation != m_greeterSyncGeneration) {
        return;
      }
      m_greeterSyncTimeoutTimer.stop();
      if (success) {
        if (!quiet) {
          notify::info(
              "Noctalia", i18n::tr("notifications.internal.greeter-sync"),
              i18n::tr("notifications.internal.greeter-sync-success")
          );
        }
        return;
      }
      if (quiet) {
        notify::error(
            "Noctalia", i18n::tr("notifications.internal.greeter-sync"), i18n::tr("settings.errors.sync-greeter")
        );
      } else {
        m_settingsWindow.markSettingsWriteError(i18n::tr("settings.errors.sync-greeter"));
      }
    });
  };

  const auto launch = greeter::syncAppearanceToGreeterAsync(
      m_configService, m_themeService.resolvedShellMode(), complete, &m_compositorPlatform, m_logindService != nullptr
  );
  if (launch == greeter::GreeterSyncLaunch::Busy) {
    return;
  }

  m_greeterSyncGeneration = generation;
  m_greeterSyncTimeoutTimer.stop();
  if (launch == greeter::GreeterSyncLaunch::Failed) {
    if (quiet) {
      notify::error(
          "Noctalia", i18n::tr("notifications.internal.greeter-sync"), i18n::tr("settings.errors.sync-greeter")
      );
    } else {
      m_settingsWindow.markSettingsWriteError(i18n::tr("settings.errors.sync-greeter"));
    }
    return;
  }
  if (launch == greeter::GreeterSyncLaunch::StagedOnly) {
    if (quiet) {
      notify::error(
          "Noctalia", i18n::tr("notifications.internal.greeter-sync"), i18n::tr("settings.errors.sync-greeter")
      );
    } else {
      notify::info(
          "Noctalia", i18n::tr("notifications.internal.greeter-sync"),
          i18n::tr("notifications.internal.greeter-sync-pending-manual")
      );
    }
    return;
  }
  const bool legacySync = launch == greeter::GreeterSyncLaunch::LaunchedLegacy;
  if (!quiet) {
    const bool customPrivilege =
        !StringUtils::trim(m_configService.config().shell.greeterSync.privilegeCommand).empty();
    const bool polkitAgentActive = m_configService.config().shell.polkitAgent && m_polkitAgent != nullptr;
    const bool inSessionPolkit = likelySupportsInSessionPolkit();
    const char* pendingBodyKey = legacySync ? "notifications.internal.greeter-sync-pending-legacy"
                                            : "notifications.internal.greeter-sync-pending";
    if (!legacySync && !customPrivilege && !polkitAgentActive && !inSessionPolkit) {
      pendingBodyKey = "notifications.internal.greeter-sync-pending-manual-pkexec";
    } else if (!legacySync && !customPrivilege && !polkitAgentActive) {
      pendingBodyKey = "notifications.internal.greeter-sync-pending-console";
    }
    notify::info("Noctalia", i18n::tr("notifications.internal.greeter-sync"), i18n::tr(pendingBodyKey));
  }

  if (!quiet) {
    const bool inSessionPolkit = likelySupportsInSessionPolkit();
    m_greeterSyncTimeoutTimer.start(std::chrono::seconds(90), [this, generation, inSessionPolkit, legacySync] {
      if (generation != m_greeterSyncGeneration) {
        return;
      }
      DeferredCall::callLater([this, generation, inSessionPolkit, legacySync] {
        if (generation != m_greeterSyncGeneration) {
          return;
        }
        notify::error(
            "Noctalia", i18n::tr("notifications.internal.greeter-sync"),
            i18n::tr(
                inSessionPolkit  ? "notifications.internal.greeter-sync-timeout"
                    : legacySync ? "notifications.internal.greeter-sync-timeout-manual"
                                 : "notifications.internal.greeter-sync-timeout-manual-pkexec"
            )
        );
        m_settingsWindow.markSettingsWriteError(
            i18n::tr(
                inSessionPolkit  ? "settings.errors.sync-greeter-timeout"
                    : legacySync ? "settings.errors.sync-greeter-timeout-manual"
                                 : "settings.errors.sync-greeter-timeout-manual-pkexec"
            )
        );
      });
    });
  }
}

void Application::scheduleGreeterAutoSync() {
  if (!m_configService.config().shell.greeterSync.autoSync
      || !greeter::appearanceSyncAvailable(m_configService.config().shell.greeterSync)) {
    return;
  }
  m_greeterAutoSyncTimer.stop();
  m_greeterAutoSyncTimer.start(std::chrono::milliseconds(1000), [this] { performGreeterSync(true); });
}

bool Application::syncShellFont() {
  text::refreshSystemFont();
  std::string family = text::resolveFontFamily(m_configService.config().shell.fontFamily);
  const float scale = m_configService.config().accessibility.fontScale;
  // Only the settings window follows the system font size, like other desktop apps; it rebuilds itself.
  m_settingsWindow.setTextScale(scale * text::currentSystemFont().textScale(Style::fontSizeBody));
  if (family == m_appliedFontFamily && scale == m_appliedTextScale) {
    return false;
  }
  kLog.info("shell font: family='{}' text scale {:.2f}", family, scale);
  m_renderContext.setTextFontFamily(family);
  m_renderContext.setTextScale(scale);
  m_appliedFontFamily = std::move(family);
  m_appliedTextScale = scale;
  return true;
}

void Application::refreshFontConsumers() {
  text::invalidateFontWeightCatalogCache();
  m_bar.reload();
  m_dock.requestLayout();
  m_desktopWidgetsController.requestLayout();
  m_lockscreenWidgetsController.requestLayout();
  m_panelManager.requestLayout();
  m_notificationToast.requestLayout();
  m_lockScreen.onFontChanged();
  m_osdOverlay.requestLayout();
  m_trayMenu.onFontChanged();
  m_backdrop.onFontChanged();
  m_settingsWindow.onFontChanged();
  m_colorPickerDialogPopup.requestLayout();
  m_glyphPickerDialogPopup.requestLayout();
  m_fileDialogPopup.requestLayout();
  m_searchPickerDialogPopup.requestLayout();
  scheduleGreeterAutoSync();
}

void Application::initLockScreenAndSession() {
  m_lockScreen.initialize(
      m_wayland, &m_renderContext, &m_configService, &m_sharedTextureCache, m_systemBus.get(), &m_compositorPlatform
  );
  m_lockScreen.setLoginBoxServices(&m_sessionActionRunner, m_mprisService.get(), &m_weatherService, &m_httpClient);
  m_wallpaper.setAutomationGate([this] {
    if (m_lockScreen.isActive()) {
      return false;
    }
    return !m_configService.config().wallpaper.automation.pauseOnFullscreen
        || !m_compositorPlatform.foreignToplevels().hasFullscreenToplevel();
  });
  m_configService.addReloadCallback([this] {
    if (m_logindService != nullptr) {
      m_logindService->setSessionLockIntegrationEnabled(m_configService.isLockScreenEnabled());
      m_logindService->setLockBeforeSuspendEnabled(m_configService.shouldLockBeforeSuspend());
    }
    m_lockScreen.onConfigChanged();
    m_lockscreenWidgetsController.onLockStateChanged();
    syncLockScreenDoNotDisturb();
  });
  m_lockScreen.setSessionHooks(
      [this] {
        m_themeService.forcarEscuro(true); // o bloqueio fica escuro, sempre
        m_idleGraceOverlay.hide();
        m_lockscreenWidgetsController.onLockStateChanged();
        syncLockScreenDoNotDisturb();
        m_idleManager.setSessionLocked(true);
        m_screenTimeService.setSessionLocked(true);
        m_hookManager.fire(HookKind::SessionLocked);
        std::thread([] { norvald::CofreCliente().trancar(); }).detach(); // tela bloqueada, cofre trancado
        if (m_logindService != nullptr) {
          m_logindService->setSessionLockedHint(true);
        }
        if (m_screenSaverService != nullptr) {
          m_screenSaverService->emitActiveChanged(true);
        }
      },
      [this] {
        m_themeService.forcarEscuro(false);
        m_idleGraceOverlay.hide();
        m_lockscreenWidgetsController.onLockStateChanged();
        syncLockScreenDoNotDisturb();
        m_idleManager.setSessionLocked(false);
        m_screenTimeService.setSessionLocked(false);
        m_hookManager.fire(HookKind::SessionUnlocked);
        releaseSleepDelayInhibitIfPending();
        requestAllSurfacesRedraw();
        // The bar skipped ticks while locked; refresh it now rather than at the next minute.
        DeferredCall::callLater([this] { m_timeService.forceTick(); });
        if (m_logindService != nullptr) {
          m_logindService->setSessionLockedHint(false);
        }
        if (m_screenSaverService != nullptr) {
          m_screenSaverService->emitActiveChanged(false);
        }
      },
      [this] {
        m_themeService.forcarEscuro(false);
        m_idleGraceOverlay.hide();
        m_lockscreenWidgetsController.onLockStateChanged();
        syncLockScreenDoNotDisturb();
        releaseSleepDelayInhibitIfPending();
        requestAllSurfacesRedraw();
      },
      [this] { releaseSleepDelayInhibitIfPending(); }
  );
  m_compositorPlatform.setOutputPowerChangeCallback([this] { m_lockScreen.onOutputPowerChanged(); });
  if (m_logindService != nullptr) {
    m_logindService->setSessionLockIntegrationEnabled(m_configService.isLockScreenEnabled());
    m_logindService->setLockBeforeSuspendEnabled(m_configService.shouldLockBeforeSuspend());
    m_logindService->setLockCallback([this] {
      if (!m_configService.isLockScreenEnabled()) {
        return;
      }
      if (!m_lockScreen.isActive()) {
        m_lockScreen.lock();
      }
    });
    m_logindService->setUnlockCallback([this] {
      if (m_lockScreen.isActive()) {
        m_lockScreen.unlock();
      }
    });
  }

  SessionActionHooks sessionActionHooks;
  // Norvald OS (22/12/2026): reabrir na próxima entrada o que estava aberto, cada um no seu espaço
  m_sessaoJanelas = std::make_unique<norvald::SessaoJanelas>([this](const std::string& app) { abrirDaSessao(app); });
  m_sessaoJanelas->iniciar();
  m_appsEsquecidos.iniciar();
  sessionActionHooks.onLogout = [this] { m_sessaoJanelas->despedir(); return m_hookManager.fireBlocking(HookKind::LoggingOut); };
  sessionActionHooks.onReboot = [this] { m_sessaoJanelas->despedir(); return m_hookManager.fireBlocking(HookKind::Rebooting); };
  sessionActionHooks.onShutdown = [this] { m_sessaoJanelas->despedir(); return m_hookManager.fireBlocking(HookKind::ShuttingDown); };
  sessionActionHooks.onBeforePlainSuspend = [this] { m_skipLockOnNextSleep = true; };
  sessionActionHooks.onPlainSuspendAborted = [this] { m_skipLockOnNextSleep = false; };
  m_sessionActionRunner.setHooks(std::move(sessionActionHooks));
  m_sessionActionRunner.setPowerConfig(m_configService.config().shell.session.power);
  m_configService.addReloadCallback(
      [this] { m_sessionActionRunner.setPowerConfig(m_configService.config().shell.session.power); }, "session-power"
  );
}

void Application::initInputDispatch() {
  m_wayland.setPointerEventCallback([this](const PointerEvent& event) {
    if (m_lockScreen.isActive()) {
      m_lockScreen.onPointerEvent(event);
      return;
    }
    if (m_windowSwitcher.isActive()) {
      if (m_windowSwitcher.onPointerEvent(event)) {
        return;
      }
      if (event.type == PointerEvent::Type::Button || event.type == PointerEvent::Type::Axis) {
        return;
      }
      // Enter/Leave/Motion fall through so other surfaces' hover state stays in sync.
    }
    if (m_colorPickerDialogPopup.onPointerEvent(event)) {
      return;
    }
    if (m_glyphPickerDialogPopup.onPointerEvent(event)) {
      return;
    }
    if (m_fileDialogPopup.onPointerEvent(event)) {
      return;
    }
    if (m_searchPickerDialogPopup.onPointerEvent(event)) {
      return;
    }
    // Region overlay is layer Overlay + exclusive keyboard; prefer it over the
    // widgets editors (Bottom / OnDemand) so confirm/cancel still work mid-edit.
    if (m_screenshotService.onPointerEvent(event)) {
      return;
    }
    if (m_pluginLayerHost.onPointerEvent(event)) {
      return;
    }
    if (m_lockscreenWidgetsController.onPointerEvent(event)) {
      return;
    }
    if (m_desktopWidgetsController.onPointerEvent(event)) {
      return;
    }
    if (m_wallpaper.onPointerEvent(event)) {
      return;
    }
    if (m_trayMenu.onPointerEvent(event)) {
      return;
    }
    if (m_settingsWindow.onPointerEvent(event)) {
      return;
    }
    if (norvald::EncaixeMenu::instance().onPointerEvent(event)) {
      return;
    }
    if (m_agenda.onPointerEvent(event)) {
      return;
    }
    if (std::ranges::any_of(m_escolhas, [&](const auto& e) { return e.second->onPointerEvent(event); })) {
      return;
    }
    if (m_arquivos.onPointerEvent(event)) {
      return;
    }
    if (m_janelaTarefas.onPointerEvent(event)) {
      return;
    }
    if (m_bar.onPointerEvent(event)) {
      return;
    }
    if (m_dock.onPointerEvent(event)) {
      return;
    }
    if (m_panelManager.onPointerEvent(event)) {
      return;
    }
    if (m_hotCorners.onPointerEvent(event)) {
      return;
    }
    if (m_bordaLateral.onPointerEvent(event)) {
      return;
    }
    m_notificationToast.onPointerEvent(event);
  });

  m_wayland.setLockKeysChangeCallback([this] {
    if (m_lockScreen.isActive()) {
      m_lockScreen.onLockKeysChanged();
    }
  });
  m_wayland.setKeyboardModifiersCallback([this](std::uint32_t modifiers) {
    m_windowSwitcher.onKeyboardModifiers(modifiers);
    m_screenshotService.onModifiersChanged();
    m_lockscreenWidgetsController.onKeyboardModifiers(modifiers);
    m_desktopWidgetsController.onKeyboardModifiers(modifiers);
  });
  m_wayland.setKeyboardEventCallback([this](const KeyboardEvent& event) {
    if (m_lockScreen.isActive()) {
      m_lockScreen.onKeyboardEvent(event);
      return;
    }
    // Grab popups are modal: while one is open it owns the keyboard and ESC
    // dismisses it before anything behind can react.
    if (ContextMenuPopup::dispatchKeyboardEvent(event)) {
      return;
    }
    if (m_trayMenu.onKeyboardEvent(event)) {
      return;
    }
    if (m_colorPickerDialogPopup.isOpen()) {
      m_colorPickerDialogPopup.onKeyboardEvent(event);
      return;
    }
    if (m_glyphPickerDialogPopup.isOpen()) {
      m_glyphPickerDialogPopup.onKeyboardEvent(event);
      return;
    }
    if (m_fileDialogPopup.isOpen()) {
      m_fileDialogPopup.onKeyboardEvent(event);
      return;
    }
    if (m_searchPickerDialogPopup.isOpen()) {
      m_searchPickerDialogPopup.onKeyboardEvent(event);
      return;
    }
    if (m_screenshotService.onKeyboardEvent(event)) {
      return;
    }
    if (m_lockscreenWidgetsController.onKeyboardEvent(event)) {
      return;
    }
    if (m_desktopWidgetsController.onKeyboardEvent(event)) {
      return;
    }
    if (m_pluginLayerHost.onKeyboardEvent(event)) {
      return;
    }
    if (m_settingsWindow.ownsKeyboardSurface(m_wayland.lastKeyboardSurface())) {
      m_settingsWindow.onKeyboardEvent(event);
      return;
    }
    if (m_agenda.ownsKeyboardSurface(m_wayland.lastKeyboardSurface())) {
      m_agenda.onKeyboardEvent(event);
      return;
    }
    for (const auto& [id, janela] : m_escolhas) {
      if (janela->ownsKeyboardSurface(m_wayland.lastKeyboardSurface())) {
        janela->onKeyboardEvent(event);
        return;
      }
    }
    if (m_arquivos.ownsKeyboardSurface(m_wayland.lastKeyboardSurface())) {
      m_arquivos.onKeyboardEvent(event);
      return;
    }
    if (m_janelaTarefas.ownsKeyboardSurface(m_wayland.lastKeyboardSurface())) {
      m_janelaTarefas.onKeyboardEvent(event);
      return;
    }
    if (m_overviewLauncherCapture.handleKeyboardEvent(event)) {
      return;
    }
    if (m_notificationToast.onKeyboardEvent(event)) {
      return;
    }
    if (m_panelManager.onKeyboardEvent(event)) {
      return;
    }
    if (m_windowSwitcher.onKeyboardEvent(event)) {
      return;
    }
  });
  m_wayland.setKeyboardFocusCallback([this](wl_surface* surface, bool entered) {
    if (!entered) {
      m_panelManager.onKeyboardFocusLost(surface);
    }
  });
}

void Application::initPanelManagerAndPanels() {
  // Panel manager must be before bar so widgets can access PanelManager::instance()
  m_panelManager.initialize(m_compositorPlatform, &m_configService, &m_renderContext);
  // 20/12/2026: "Ajustes" de qualquer caminho (IPC, .desktop, plugins) abre a Central nossa, não a janela antiga.
  m_panelManager.setOpenSettingsWindowCallback([this](std::string context) {
    wl_output* output = m_compositorPlatform.preferredInteractiveOutput(std::chrono::milliseconds(1200));
    m_panelManager.showPanel("central", PanelOpenRequest{.output = output, .context = std::move(context)});
  });
  m_panelManager.setCloseSettingsWindowCallback([this] { m_settingsWindow.close(); });
  m_panelManager.setToggleSettingsWindowCallback([this](std::string context) {
    wl_output* output = m_compositorPlatform.preferredInteractiveOutput(std::chrono::milliseconds(1200));
    m_panelManager.togglePanel("central", PanelOpenRequest{.output = output, .context = std::move(context)});
  });
  m_panelManager.setCloseDesktopWidgetsEditorCallback([this] {
    if (m_desktopWidgetsController.isEditing()) {
      m_desktopWidgetsController.exitEdit();
    }
  });
  m_settingsWindow.setOpenWallpaperPanel([this] {
    wl_output* output = m_compositorPlatform.preferredInteractiveOutput(std::chrono::milliseconds(1200));
    m_panelManager.showPanel("central", PanelOpenRequest{.output = output, .context = "wallpaper"});
  });
  m_settingsWindow.setCalendarService(&m_calendarService);
  m_calendarService.setCredentialChangeCallback([this] {
    m_settingsWindow.onExternalOptionsChanged();
    retrySecretServiceConsumers();
  });
  m_settingsWindow.setClipboardService(&m_clipboardService);
  m_settingsWindow.setNotificationManager(&m_notificationManager);
  m_clipboardService.setPersistenceChangeCallback([this] { m_settingsWindow.onExternalOptionsChanged(); });
  m_settingsWindow.setResetEncryptedStorage([this] {
    const bool clipboardCleared = m_clipboardService.clearEncryptedPersistenceForRecovery();
    const bool calendarCleared = m_calendarService.clearEncryptedCacheForRecovery();
    const bool notificationsCleared = m_notificationManager.clearEncryptedHistoryForRecovery();
    if (!clipboardCleared || !calendarCleared || !notificationsCleared) {
      m_settingsWindow.showTransientStatus(i18n::tr("settings.storage-recovery.error-delete"), true);
      m_settingsWindow.onExternalOptionsChanged();
      return;
    }
    m_storageKeyProvider.resetAfterEncryptedDataCleared([this](bool success) {
      m_settingsWindow.showTransientStatus(
          i18n::tr(success ? "settings.storage-recovery.success" : "settings.storage-recovery.error-key"), !success
      );
      m_settingsWindow.onExternalOptionsChanged();
    });
  });
  auto clipboardPanel = std::make_unique<ClipboardPanel>(&m_clipboardService, &m_configService, &m_asyncTextureCache);
  clipboardPanel->setActivateCallback([this](const ClipboardEntry& entry) {
    const ClipboardAutoPasteMode mode = m_configService.config().shell.clipboardAutoPaste;
    if (mode == ClipboardAutoPasteMode::Off) {
      m_panelManager.close();
      return;
    }
    // Auto-paste injects a keystroke into whatever holds keyboard focus. The animated close keeps
    // the panel surface (and its keyboard focus) alive for the duration of the reveal animation, so
    // the keys would land on the closing panel instead of the target window. Close without animation
    // so focus returns to the toplevel before we paste, mirroring the launcher's app-launch close.
    m_panelManager.closePanel(false);
    const bool isImage = entry.isImage();
    m_clipboardAutoPasteTimer.stop();
    m_clipboardAutoPasteTimer.start(std::chrono::milliseconds(Style::animFast + 30), [this, isImage] {
      DeferredCall::callLater([this, isImage] {
        const ClipboardAutoPasteMode activeMode = m_configService.config().shell.clipboardAutoPaste;
        (void)clipboard_paste::pasteEntry(isImage, activeMode, m_virtualKeyboardService);
      });
    });
  });
  m_panelManager.registerPanel("clipboard", std::move(clipboardPanel));
  syncClipboardService();
  m_panelManager.registerPanel("session", std::make_unique<SessionPanel>(&m_configService, m_sessionActionRunner));
  auto confirmaSessao = std::make_unique<ConfirmaSessaoPanel>();
  ConfirmaSessaoPanel* confirmaSessaoPtr = confirmaSessao.get();
  m_panelManager.registerPanel("confirma-sessao", std::move(confirmaSessao));
  m_sessionActionRunner.setConfirmador([confirmaSessaoPtr](std::string acao, std::function<void()> executar) {
    confirmaSessaoPtr->pedir(std::move(acao), std::move(executar));
  });
  const ControlCenterServices servicosCasca{
      .notifications = &m_notificationManager,
      .audio = m_pipewireService.get(),
      .tray = m_trayService.get(),
      .easyEffects = m_easyEffectsService.get(),
      .mpris = m_mprisService.get(),
      .config = &m_configService,
      .httpClient = &m_httpClient,
      .weather = &m_weatherService,
      .spectrum = m_pipewireSpectrum.get(),
      .upower = m_upowerService.get(),
      .powerProfiles = m_powerProfilesService.get(),
      .network = m_networkService.get(),
      .modem = m_modemManagerService.get(),
      .networkSecrets = m_networkSecretAgent.get(),
      .externalIp = &m_externalIpService,
      .bluetooth = m_bluetoothService.get(),
      .bluetoothAgent = m_bluetoothAgent.get(),
      .brightness = m_brightnessService.get(),
      .sysmon = m_systemMonitor.get(),
      .screenTime = &m_screenTimeService,
      .nightLight = &m_gammaService,
      .theme = &m_themeService,
      .idleInhibitor = &m_idleInhibitor,
      .dependencies = &m_dependencyService,
      .platform = &m_compositorPlatform,
      .ipc = &m_ipcService,
      .wallpaper = &m_wallpaper,
      .calendar = &m_calendarService,
      .scriptApi = &m_scriptApi,
      .fileWatcher = &m_fileWatcher,
      .clipboard = &m_clipboardService,
      .accounts = m_accountsService.get(),
      .thumbnails = &m_thumbnailService,
  };
  auto controlCenterPanel = std::make_unique<ControlCenterPanel>(servicosCasca);
  m_panelManager.registerPanel("control-center", std::move(controlCenterPanel));
  // Norvald OS (13/12/2026): o painel rápido do protótipo, com os mesmos serviços da central
  m_panelManager.registerPanel("rapido", std::make_unique<NorvaldRapidoPanel>(servicosCasca));
  // 22/12/2026: o menu do Bluetooth, do Wi-Fi e do som, embaixo do ícone clicado
  m_panelManager.registerPanel("menu-sistema", std::make_unique<NorvaldMenuSistemaPanel>(servicosCasca));
  // Norvald OS (14/12/2026): o painel do meio (avisos | tarefas | agenda), embaixo da pílula da hora
  m_panelManager.registerPanel("meio", std::make_unique<NorvaldMeioPanel>(servicosCasca, m_googleTarefas.get()));
  // 22/12 (ele: a ilha sozinha no topo): o rápido também mora dentro do meio, como a página "Sistema"
  m_panelManager.hospedar("rapido", "meio");
  // 21/12/2026 (v4): a ilha espiada (mouse parado na hora)
  m_panelManager.registerPanel("ilha", std::make_unique<NorvaldIlhaPanel>(servicosCasca));
  // Norvald OS (14/12/2026): a grade de apps (Launchpad) do botão do dock
  m_panelManager.registerPanel("apps", std::make_unique<NorvaldAppsPanel>(servicosCasca));
  // Norvald OS (22/12/2026): a colinha de atalhos (Cmd segurado ~1 s; ver colinha-keyd-22-12.md)
  m_panelManager.registerPanel("colinha", std::make_unique<NorvaldColinhaPanel>(servicosCasca));
  // Norvald OS (14/12/2026): o lançador do protótipo (Super, Alt+Espaço e mouse parado na hora)
  m_panelManager.registerPanel("lancador", std::make_unique<NorvaldLancadorPanel>(servicosCasca));
  // Norvald OS (14/12/2026): a Central de configurações do protótipo; a janela da Noctalia vira "Opções avançadas"
  // Norvald OS (14/12/2026): o cartão dos espaços de trabalho, aberto pela pílula da esquerda
  // Norvald OS (14/12/2026): a prateleira rápida, aberta pelo fio da borda esquerda
  m_panelManager.registerPanel("prateleira", std::make_unique<NorvaldPrateleiraPanel>(servicosCasca));
  m_panelManager.registerPanel("espacos", std::make_unique<NorvaldEspacosPanel>(servicosCasca));
  // 15/12/2026: no lugar do papel.py (timer do systemd); a Central mostra e escolhe por ele
  m_papelDoDia = std::make_unique<norvald::PapelDoDia>(&m_configService, &m_wallpaper);
  m_papelDoDia->iniciar();
  m_panelManager.registerPanel(
      "central", std::make_unique<NorvaldCentralPanel>(servicosCasca, m_contasOnline.get(), m_papelDoDia.get())
  );
  // 18/12/2026: o lançador da Noctalia (painel "launcher") saiu; o nosso é o "lancador" (registrado acima).
  // m_launcherPanel fica nulo: plugins e dmenu já tratam nulo.
  m_configService.addReloadCallback(
      [this] {
        if (m_launcherPanel != nullptr) {
          m_launcherPanel->syncUsageOrderingState();
        }
      },
      "launcher-usage"
  );
  m_settingsWindow.setResetLauncherUsage([this] {
    if (m_launcherPanel != nullptr) {
      m_launcherPanel->clearUsage();
    }
    notify::info(
        "Noctalia", i18n::tr("notifications.internal.launcher-usage-reset"),
        i18n::tr("notifications.internal.launcher-usage-reset-success")
    );
  });
  m_settingsWindow.setResetScreenTime([this] {
    m_screenTimeService.clearAll();
    notify::info(
        "Noctalia", i18n::tr("notifications.internal.screen-time-reset"),
        i18n::tr("notifications.internal.screen-time-reset-success")
    );
  });
  reloadPluginLauncherProviders();
  reloadDmenuProviders();
  reloadPluginPanels();
  reloadPluginLayers();
  m_configService.addReloadCallback([this] { m_pluginLayerHost.onConfigReload(); });
  m_overviewLauncherCapture.initialize(m_wayland, &m_renderContext, m_compositorPlatform, m_panelManager);
  m_overviewLauncherCapture.setEnabled(overviewTypeToLaunchEnabled(m_configService));
  m_overviewLauncherCapture.setOpenLauncherCallback(
      [this](std::string_view initialQuery, wl_output* output, std::string_view sourceBarName) {
        if (m_panelManager.isOpenPanel("launcher")) {
          return;
        }
        m_panelManager.openPanel(
            "launcher", PanelOpenRequest{.output = output, .context = initialQuery, .sourceBarName = sourceBarName}
        );
      }
  );
  m_compositorPlatform.setOverviewChangeCallback([this] {
    m_overviewLauncherCapture.sync();
    m_bar.scheduleSmartAutoHideReevaluation();
    m_dock.scheduleSmartAutoHideReevaluation();
  });
  m_panelManager.setPanelOpenedCallback([this] {
    m_overviewLauncherCapture.sync();
    if (m_panelManager.isAttachedOpen()) {
      m_bar.revealAutoHideForAttachedPanel(
          m_panelManager.attachedPanelOutput(), m_panelManager.attachedSourceBarName()
      );
    }
  });
  m_panelManager.setPanelClosedCallback([this] {
    m_overviewLauncherCapture.sync();
    m_bar.rearmTooltipForHoveredWidget();
    m_bar.reevaluateAutoHide();
    // Widgets that stay visible while their panel is open re-evaluate on the next update.
    m_bar.refresh();
  });
  m_configService.addReloadCallback([this] {
    m_overviewLauncherCapture.setEnabled(overviewTypeToLaunchEnabled(m_configService));
  });
  m_overviewLauncherCapture.sync();
  m_panelManager.registerPanel(
      "wallpaper",
      std::make_unique<WallpaperPanel>(
          &m_wayland, &m_configService, &m_thumbnailService, &m_wallpaperScanner, &m_themeService
      )
  );
  m_panelManager.registerPanel("tray-drawer", std::make_unique<TrayDrawerPanel>(m_trayService.get(), &m_configService));
  m_panelManager.registerPanel("polkit", std::make_unique<PolkitPanel>(&m_configService, [this] {
                                 return m_polkitAgent.get();
                               }));
  m_panelManager.registerPanel("setup-wizard", std::make_unique<SetupWizardPanel>(&m_configService, &m_wayland));

  // 20/12/2026: o assistente "Bem-vindo ao Noctalia" não abre mais sozinho em conta nova.
}

void Application::initNotificationAndOsd() {
  m_notificationManager.setAcaoFeitaCallback([this](const Notification& aviso, const std::string& chave) {
    m_avisoJanela.acaoFeita(aviso, chave);
  });
  m_notificationManager.setOrigem({
      .chegou = [](NotificationRequest& aviso) { norvald::vestirAvisoDeSite(aviso, desktopEntries()); },
      .tem = [this](const Notification& aviso) { return m_avisoJanela.temOrigem(aviso); },
      .abrir = [this](const Notification& aviso) { m_avisoJanela.abrirOrigem(aviso); },
  });
  m_cofrePedidos.comecar();
  m_notificationToast.initialize(
      m_wayland, m_compositorPlatform, &m_configService, &m_notificationManager, &m_renderContext, &m_httpClient
  );
  m_configService.addReloadCallback([this] { m_notificationToast.onConfigReload(); });
  auto applyNotificationFilterConfig = [this] {
    m_notificationManager.setFilters(m_configService.config().notification.filters);
  };
  auto applyHistoryRetention = [this] {
    m_notificationManager.setHistoryRetentionHours(m_configService.config().notification.historyRetentionHours);
  };
  auto applyDismissedHistory = [this] {
    m_notificationManager.setKeepDismissedInHistory(m_configService.config().notification.keepDismissedInHistory);
  };
  applyDismissedHistory();
  m_configService.addReloadCallback(applyDismissedHistory);
  applyHistoryRetention();
  m_configService.addReloadCallback(applyHistoryRetention);
  applyNotificationFilterConfig();
  m_configService.addReloadCallback(applyNotificationFilterConfig);
  m_configService.setNotificationManager(&m_notificationManager);
  m_notificationManager.setSoundPlayer(m_soundPlayer.get());

  TooltipManager::instance().initialize(m_wayland, &m_configService, &m_renderContext);
  m_osdOverlay.initialize(m_wayland, m_compositorPlatform, &m_configService, &m_renderContext);
  m_windowSwitcher.initialize(m_wayland, &m_renderContext, m_compositorPlatform, &m_configService);
  m_configService.addReloadCallback([this] { m_windowSwitcher.onConfigReload(); });
  m_configService.addReloadCallback([this] { m_osdOverlay.onConfigReload(); });
  m_scriptApi.setShowOsdHook(
      [this](const std::string& icon, const std::string& value, std::optional<double> progress, bool inactive) {
        m_osdOverlay.show(customOsdContent(icon, value, progress, inactive));
      }
  );
  m_idleGraceOverlay.initialize(m_wayland, &m_renderContext);
  m_pluginIdleWatches.initialize(m_wayland);
  m_wayland.extension<ShellGlobals>().setIdleCapabilitiesReadyCallback([this] {
    m_idleManager.reload(m_configService.config().idle);
    m_pluginIdleWatches.onCapabilitiesReady();
  });
  m_idleManager.initialize(
      m_wayland,
      [this](
          const std::string& behaviorName, std::chrono::milliseconds fadeIn, bool willLockSession,
          std::function<void()> onFadeComplete
      ) {
        (void)behaviorName;
        (void)willLockSession;
        const std::uint64_t generation = ++m_idleGraceOverlayGeneration;
        // Snapshot before the overlay fades in. A lock behavior can join an
        // already-active grace period after this callback has run.
        if (m_configService.isLockScreenEnabled()) {
          m_lockScreen.primeDesktopCaptures();
        }
        DeferredCall::callLater([this, generation, fadeIn, done = std::move(onFadeComplete)] mutable {
          if (generation != m_idleGraceOverlayGeneration) {
            return;
          }
          m_idleGraceOverlay.show(fadeIn, std::move(done));
        });
      },
      [this](bool userCancelled, bool willLockSession) {
        ++m_idleGraceOverlayGeneration;
        // Keep the overlay only when handing off to Noctalia's lock screen (avoids a flash).
        // External lockers never take ownership; deferred hide also races with suspend.
        const bool handoffToLockScreen = !userCancelled && willLockSession && m_configService.isLockScreenEnabled();
        if (!handoffToLockScreen) {
          m_idleGraceOverlay.hide();
          m_lockScreen.clearPrimedDesktopCaptures();
        }
      }
  );
  m_idleManager.setActionRunner(
      [this](const IdleBehaviorConfig& /*behavior*/, const IdleActionRequest& action) -> bool {
        return runIdleAction(action);
      }
  );
  m_idleManager.setLiveIdleChangeCallback([this] {
    DeferredCall::callLater([this] { m_settingsWindow.onIdleLiveStatusChanged(); });
  });
  m_idleManager.reload(m_configService.config().idle);
  try {
    m_screenSaverService = std::make_unique<ScreenSaverService>(m_systemBus.get());
    if (m_screenSaverService->active()) {
      m_screenSaverService->setChangeCallback([this](std::int64_t locks) {
        m_idleManager.setScreenSaverInhibitLocks(locks);
        m_pluginIdleWatches.setScreenSaverInhibited(locks > 0);
      });
      m_idleManager.setScreenSaverInhibitLocks(m_screenSaverService->inhibitLocks());
      m_pluginIdleWatches.setScreenSaverInhibited(m_screenSaverService->inhibitLocks() > 0);
      m_settingsWindow.setScreenSaverService(m_screenSaverService.get());
    } else {
      m_screenSaverService.reset();
    }
  } catch (const std::exception& e) {
    kLog.warn("idle inhibit service disabled: {}", e.what());
    m_screenSaverService.reset();
  }
  m_configService.addReloadCallback(
      [this] {
        if (m_configService.lastChange().idle) {
          m_idleManager.reload(m_configService.config().idle);
        }
      },
      "idle"
  );
  m_audioOsd.bindOverlay(m_osdOverlay);
  m_audioOsd.setSoundPlayer(m_soundPlayer.get());
  m_screenshotService.setSoundPlayer(m_soundPlayer.get());
  m_brightnessOsd.bindOverlay(m_osdOverlay);
  if (m_brightnessService != nullptr) {
    m_brightnessOsd.primeFromService(*m_brightnessService);
  }
  m_keyboardBacklightOsd.bindOverlay(m_osdOverlay);
  if constexpr (kLockKeysEnabled) {
    m_lockKeysOsd.bindOverlay(m_osdOverlay);
    m_lockKeysOsd.primeFromService(m_lockKeysService);
  }
  m_keyboardLayoutOsd.bindOverlay(m_osdOverlay);
  m_keyboardLayoutOsd.prime(m_compositorPlatform);
  m_mediaOsd.bindOverlay(m_osdOverlay);
  m_privacyOsd.bindOverlay(m_osdOverlay);
  m_privacyOsd.configure(m_configService.config());
  m_configService.addReloadCallback(
      [this] {
        if (m_configService.lastChange().shell) {
          m_privacyOsd.onConfigReload(m_configService.config(), m_pipewireService.get());
          m_bar.refresh();
        }
      },
      "privacy-filters"
  );
}

void Application::initBarDockAndLayout() {
  m_trayMenu.initialize(m_wayland, &m_configService, m_trayService.get(), &m_renderContext);
  m_trayMenu.setClosedCallback([this] { m_bar.reevaluateAutoHideAfterPopup(); });

  m_bar.initialize({
      .platform = m_compositorPlatform,
      .config = m_configService,
      .notifications = &m_notificationManager,
      .tray = m_trayService.get(),
      .audio = m_pipewireService.get(),
      .easyEffects = m_easyEffectsService.get(),
      .upower = m_upowerService.get(),
      .sysmon = m_systemMonitor.get(),
      .powerProfiles = m_powerProfilesService.get(),
      .network = m_networkService.get(),
      .modem = m_modemManagerService.get(),
      .externalIp = &m_externalIpService,
      .idleInhibitor = &m_idleInhibitor,
      .mpris = m_mprisService.get(),
      .audioSpectrum = m_pipewireSpectrum.get(),
      .httpClient = &m_httpClient,
      .weather = &m_weatherService,
      .renderContext = &m_renderContext,
      .nightLight = &m_gammaService,
      .theme = &m_themeService,
      .bluetooth = m_bluetoothService.get(),
      .brightness = m_brightnessService.get(),
      .lockKeys = kLockKeysEnabled ? &m_lockKeysService : nullptr,
      .clipboard = &m_clipboardService,
      .fileWatcher = &m_fileWatcher,
      .screenshots = &m_screenshotService,
      .scriptApi = &m_scriptApi,
  });
  m_idleInhibitor.setAnchorSurfacesProvider([this] { return m_bar.caffeineAnchorSurfaces(); });
  m_panelManager.setOpenWidgetSettingsCallback([this](std::string barName, std::string widgetName) {
    m_settingsWindow.openToBarWidget(std::move(barName), std::move(widgetName));
  });
  m_panelManager.setOpenPluginSettingsCallback([this](std::string pluginId) {
    return m_settingsWindow.openToPlugin(std::move(pluginId));
  });
  m_panelManager.setAttachedPanelGeometryCallback(
      [this](wl_output* output, std::string_view barName, std::optional<AttachedPanelGeometry> geometry) {
        m_bar.setAttachedPanelGeometry(output, barName, geometry);
      }
  );
  m_panelManager.setClickShieldExcludeRectsProvider([this](wl_output* output) {
    return m_bar.surfaceRectsForOutput(output);
  });
  m_panelManager.setFocusGrabBarSurfacesProvider([this] { return m_bar.allBarSurfaces(); });
  m_panelManager.setAttachedPanelAvailabilityCallback([this](wl_output* output, std::string_view barName) {
    return m_bar.canAttachPanelToBar(output, barName);
  });
  m_panelManager.setBarConfigProvider([this](wl_output* output, std::string_view barName) {
    return m_bar.configForBar(output, barName);
  });
  m_panelManager.setAttachedPanelStateCallback([this](wl_output* output, std::string_view barName, bool open) {
    m_bar.setAttachedPanelOpen(output, barName, open);
  });
  m_panelManager.setAttachedPanelBarSettledCallback([this](wl_output* output, std::string_view barName) {
    return m_bar.isAttachedPanelBarSettled(output, barName);
  });
  m_bar.setAutoHideSuppressionCallback([this](const BarInstance& instance) {
    if (m_trayMenu.isOpen()) {
      return true;
    }
    return m_panelManager.isAttachedOpen() && m_panelManager.attachedSourceBarName() == instance.barConfig.name;
  });
  // When config reloads, refresh any open panel: bar-driven attached decoration restyle and
  // shell-driven compositor blur.
  m_configService.addReloadCallback([this] { m_panelManager.onConfigReloaded(); });
  m_configService.addReloadCallback([this] {
    if (m_configService.lastChange().shell) {
      reloadDmenuProviders();
    }
  });
  m_configService.addReloadCallback([this] { m_screenCorners.onConfigReload(); });
  m_configService.addReloadCallback([this] { m_hotCorners.onConfigReload(); });

  m_layerPopupHosts.registerHost(
      [this](wl_surface* surface) {
        if (auto context = m_lockscreenWidgetsController.popupParentContextForSurface(surface); context.has_value()) {
          return context;
        }
        return m_desktopWidgetsController.popupParentContextForSurface(surface);
      },
      {}, {},
      [this] {
        if (auto context = m_lockscreenWidgetsController.fallbackPopupParentContext(); context.has_value()) {
          return context;
        }
        return m_desktopWidgetsController.fallbackPopupParentContext();
      }
  );
  m_layerPopupHosts.registerHost(
      [this](wl_surface* surface) { return m_panelManager.popupParentContextForSurface(surface); },
      [this](wl_surface* surface) { m_panelManager.beginAttachedPopup(surface); },
      [this](wl_surface* surface) { m_panelManager.endAttachedPopup(surface); },
      [this] { return m_panelManager.fallbackPopupParentContext(); }
  );
  m_layerPopupHosts.registerHost(
      [this](wl_surface* surface) { return m_bar.popupParentContextForSurface(surface); },
      [this](wl_surface* surface) { m_bar.beginAttachedPopup(surface); },
      [this](wl_surface* surface) { m_bar.endAttachedPopup(surface); },
      [this] {
        return m_bar.preferredPopupParentContext(
            m_compositorPlatform.preferredInteractiveOutput(std::chrono::milliseconds(1200))
        );
      }
  );
  m_layerPopupHosts.registerHost(
      [this](wl_surface* surface) { return m_settingsWindow.popupParentContextForSurface(surface); }, {}, {},
      [this] { return m_settingsWindow.fallbackPopupParentContext(); }
  );

  const auto dialogSettings = dialogPopupSettings(m_configService);
  m_colorPickerDialogPopup.initialize(m_wayland, dialogSettings, m_renderContext, m_layerPopupHosts);
  m_glyphPickerDialogPopup.initialize(m_wayland, dialogSettings, m_renderContext, m_layerPopupHosts);
  m_fileDialogPopup.initialize(m_wayland, dialogSettings, m_renderContext, m_layerPopupHosts, m_thumbnailService);
  m_searchPickerDialogPopup.initialize(m_wayland, dialogSettings, m_renderContext, m_layerPopupHosts);
  SearchPickerDialog::setPopup(&m_searchPickerDialogPopup);
  m_settingsWindow.initializeDialogPresenter(
      m_colorPickerDialogPopup, m_glyphPickerDialogPopup, m_fileDialogPopup, m_thumbnailService
  );
  ColorPickerDialog::setPresenter(m_settingsWindow.colorPickerDialogPresenter());
  GlyphPickerDialog::setPresenter(m_settingsWindow.glyphPickerDialogPresenter());
  FileDialog::setPresenter(m_settingsWindow.fileDialogPresenter());
}

void Application::initWidgetControllersAndCallbacks() {
  auto shouldRefreshControlCenter = [this] { return m_panelManager.isOpenPanel("control-center") || m_panelManager.isOpenPanel("rapido") || m_panelManager.isOpenPanel("menu-sistema") || m_panelManager.isOpenPanel("meio"); };

  m_dock.initialize(m_compositorPlatform, &m_configService, &m_renderContext);
  // 22/12 (ele): janela maximizada antes do dock existir (login, casca reiniciada) passava por baixo dele; quando o
  // dock já reservou o espaço, as maximizadas recalculam o tamanho e param acima dele
  {
    static Timer reajuste;
    reajuste.start(std::chrono::milliseconds(2500),
                   [] { norvald::reajustarMaximizadas(); });
  }
  // dock fixo ↔ oculto (ou de outro tamanho): as maximizadas acompanham na hora
  {
    const auto medida = [this] {
      const auto& d = m_configService.config().dock;
      return d.enabled && d.reservaDeFato() ? d.iconSize + d.marginEdge : 0;
    };
    m_configService.addReloadCallback([this, medida, antes = medida()]() mutable {
      const auto agora = medida();
      if (agora == antes) return;
      antes = agora;
      static Timer reajuste;
      reajuste.start(std::chrono::milliseconds(500),
                     [] { norvald::reajustarMaximizadas(); });
    });
  }
  const DesktopWidgetScriptDeps desktopWidgetScriptDeps{
      .scriptApi = &m_scriptApi,
      .fileWatcher = &m_fileWatcher,
      .clipboard = &m_clipboardService,
      .configService = &m_configService,
  };
  const DesktopWidgetRuntimeServices desktopWidgetRuntime{
      .calendar = &m_calendarService,
      .platform = &m_compositorPlatform,
      .pipewire = m_pipewireService.get(),
      .pipewireSpectrum = m_pipewireSpectrum.get(),
      .weather = &m_weatherService,
      .mpris = m_mprisService.get(),
      .httpClient = &m_httpClient,
      .sysmon = m_systemMonitor.get(),
      .scriptDeps = desktopWidgetScriptDeps,
  };
  const DesktopWidgetServices lockscreenWidgetServices{
      .wayland = m_wayland,
      .config = &m_configService,
      .renderContext = &m_renderContext,
      .runtime = desktopWidgetRuntime,
      .textureCache = &m_sharedTextureCache,
  };
  const DesktopWidgetServices desktopWidgetServices{
      .wayland = m_wayland,
      .config = &m_configService,
      .renderContext = &m_renderContext,
      .runtime = desktopWidgetRuntime,
      .textureCache = &m_sharedTextureCache,
  };
  m_lockscreenWidgetsController.initialize({
      .widgets = lockscreenWidgetServices,
      .lockScreen = m_lockScreen,
      .bar = m_bar,
      .dock = m_dock,
      .desktopWidgets = &m_desktopWidgetsController,
  });
  m_desktopWidgetsController.initialize({
      .widgets = desktopWidgetServices,
      .lockscreenWidgets = &m_lockscreenWidgetsController,
  });
  m_desktopWidgetsController.setOnEnterEditCallback([this] { m_settingsWindow.closeForWidgetEditor(); });
  m_lockscreenWidgetsController.setOnEnterEditCallback([this] { m_settingsWindow.closeForWidgetEditor(); });
  const auto restoreSettingsAfterWidgetEditor = [this] {
    DeferredCall::callLater([this] {
      if (!m_desktopWidgetsController.isEditing() && !m_lockscreenWidgetsController.isEditing()) {
        m_settingsWindow.reopenAfterWidgetEditor();
      }
    });
  };
  m_desktopWidgetsController.setOnExitEditCallback(restoreSettingsAfterWidgetEditor);
  m_lockscreenWidgetsController.setOnExitEditCallback(restoreSettingsAfterWidgetEditor);
  m_iconThemePollSource.setChangeCallback([this] { onIconThemeChanged(); });

  for (const auto& file : text::systemFontWatchFiles()) {
    m_fileWatcher.watch(
        file,
        [this] {
          if (syncShellFont()) {
            refreshFontConsumers();
          }
        },
        FileWatcher::WatchTrigger::WriteCompleted
    );
  }

  m_configService.addReloadCallback(
      [this] {
        if (syncShellFont()) {
          refreshFontConsumers();
        }
      },
      "shell-font-family"
  );

  bool lastRtl = i18n::Service::instance().rtl();
  m_configService.addReloadCallback(
      [this, lastRtl] mutable {
        const bool rtl = i18n::Service::instance().rtl();
        if (rtl == lastRtl) {
          return;
        }

        lastRtl = rtl;
        Style::setRtl(rtl);
        m_renderContext.setTextBaseDirection(rtl);
        m_bar.requestLayout();
        m_dock.requestLayout();
        m_desktopWidgetsController.requestLayout();
        m_lockscreenWidgetsController.requestLayout();
        m_panelManager.requestLayout();
        m_notificationToast.requestLayout();
        m_lockScreen.onFontChanged();
        m_osdOverlay.requestLayout();
        m_trayMenu.onFontChanged();
        m_backdrop.onFontChanged();
        m_settingsWindow.onFontChanged();
        m_colorPickerDialogPopup.requestLayout();
        m_glyphPickerDialogPopup.requestLayout();
        m_fileDialogPopup.requestLayout();
        m_searchPickerDialogPopup.requestLayout();
        scheduleGreeterAutoSync();
      },
      "shell-language-direction"
  );

  m_timeService.setTickCallback([this] {
    m_wallpaper.onSecondTick();
    if (m_lockScreen.isActive()) {
      m_lockscreenWidgetsController.onSecondTick();
    } else {
      m_bar.onSecondTick();
      m_desktopWidgetsController.onSecondTick();
      m_lockscreenWidgetsController.onSecondTick();
      m_settingsWindow.onSecondTick();
    }
  });
  m_timeService.setPrecisionProvider([this] { return timePrecisionNeeded(); });
  m_timeService.setDeadlineProvider([this] { return m_wallpaper.nextAutomationDeadline(); });

  if (m_pipewireService != nullptr) {
    m_pipewireService->setChangeCallback([this, shouldRefreshControlCenter] {
      if (m_pipewireSpectrum != nullptr) {
        m_pipewireSpectrum->handleAudioStateChanged();
      }
      m_bar.refresh();
      m_desktopWidgetsController.requestUpdate();
      if (shouldRefreshControlCenter()) {
        m_panelManager.refresh();
      }
      if (m_pipewireService != nullptr) {
        m_audioOsd.onAudioStateChanged(*m_pipewireService);
        m_privacyOsd.onPrivacyStateChanged(*m_pipewireService);
      }
    });
    // The first sync can already have completed while the service was created, before this callback existed.
    m_audioOsd.onAudioStateChanged(*m_pipewireService);
    m_pipewireService->setVolumePreviewCallback([this](bool isInput, std::uint32_t id, float volume, bool muted) {
      if (isInput) {
        m_audioOsd.showInput(id, volume, muted);
      } else {
        m_audioOsd.showOutput(id, volume, muted);
      }
    });
  }
  if (m_easyEffectsService != nullptr) {
    m_easyEffectsService->setChangeCallback([this, shouldRefreshControlCenter] {
      m_bar.refresh();
      if (shouldRefreshControlCenter()) {
        m_panelManager.refresh();
      }
    });
  }

  // Wire the corner surface owners here alongside the dock. Surface creation and
  // stacking order live entirely in reconcileOutputSurfaces(): screen corners and
  // the hot-corner trigger zones are built after the bar and dock so they are
  // never occluded by shell chrome on their shared layer.
  m_screenCorners.initialize(m_wayland, &m_configService, &m_renderContext);
  m_hotCorners.initialize(m_wayland, &m_configService, &m_renderContext);
  m_bordaLateral.initialize(m_wayland, &m_renderContext);
  m_bordaLateral.iniciarArrasto(m_wayland.dataDeviceManager()); // 21/12: prateleira sai ao arrastar
  norvald::EncaixeMenu::instance().initialize(m_wayland, &m_renderContext, &m_configService);
  m_arquivos.initialize(m_wayland, &m_renderContext, &m_configService, &m_httpClient, &m_clipboardService);
  iniciarSeletor();
  norvald::escolherPasta() = [this](std::function<void(const std::filesystem::path&)> pronto) {
    norvald::PedidoEscolha pedido;
    pedido.tipo = norvald::PedidoEscolha::Tipo::Pasta;
    pedido.titulo = "Guardar em";
    pedido.botao = "Guardar aqui";
    m_arquivos.escolher(std::move(pedido), [pronto = std::move(pronto)](const norvald::RespostaEscolha& r) {
      pronto(r.ok && !r.caminhos.empty() ? r.caminhos.front() : std::filesystem::path{});
    });
  };
  norvald::abrirNoArquivos() = [this](const std::string& pasta) { m_arquivos.abrir(pasta); };
  m_agenda.initialize(
      m_wayland, &m_renderContext, &m_configService, &m_httpClient, &m_calendarService, m_goaToken.get()
  );
  norvald::abrirContas() = [] {
    PanelManager::instance().openPanel("central", PanelOpenRequest{.context = "contas"});
  };
  norvald::abrirNaAgenda() = [this](const std::string& data) { m_agenda.abrir(data); };
  m_janelaTarefas.initialize(m_wayland, &m_renderContext, &m_configService, m_googleTarefas.get());
  norvald::abrirTarefas() = [this] { m_janelaTarefas.abrir(); };
}

void Application::iniciarSeletor() {
  if (m_bus == nullptr) return;
  try {
    m_seletorPortal = std::make_unique<SeletorPortal>(
        *m_bus,
        [this](std::uint64_t id, norvald::PedidoEscolha pedido) {
          auto& janela = m_escolhas[id];
          janela = std::make_unique<NorvaldArquivosJanela>();
          janela->initialize(m_wayland, &m_renderContext, &m_configService, &m_httpClient, &m_clipboardService);
          janela->escolher(std::move(pedido), [this, id](const norvald::RespostaEscolha& resposta) {
            m_seletorPortal->responder(id, resposta);
            // a resposta sai de dentro da própria janela: ela só pode sumir na volta seguinte
            DeferredCall::callLater([this, id] { m_escolhas.erase(id); });
          });
        },
        [this](std::uint64_t id) {
          if (const auto it = m_escolhas.find(id); it != m_escolhas.end()) it->second->fechar();
        }
    );
  } catch (const std::exception& e) {
    kLog.warn("seletor de arquivos do sistema desligado: {}", e.what());
    m_seletorPortal.reset();
  }
}

TimeService::Precision Application::timePrecisionNeeded() const {
  // Only a visible clock that renders seconds needs the finer boundary. The
  // bar, desktop, and lockscreen hosts each report only their live widgets.
  if (m_bar.wantsSecondTicks()
      || m_desktopWidgetsController.wantsSecondTicks()
      || m_lockscreenWidgetsController.wantsSecondTicks()
      || m_settingsWindow.wantsSecondTicks()) {
    return TimeService::Precision::Second;
  }
  // Minute is the idle floor: it settles minute-aligned clocks. Wallpaper
  // automation wakes through its own deadline instead.
  return TimeService::Precision::Minute;
}
