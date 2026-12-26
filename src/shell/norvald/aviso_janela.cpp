#include "shell/norvald/aviso_janela.h"

#include "compositors/compositor_platform.h"
#include "i18n/i18n.h"
#include "notification/notification_manager.h"
#include "system/app_identity.h"
#include "system/desktop_entry.h"
#include "util/string_utils.h"

#include <algorithm>
#include <array>

namespace {
  constexpr auto kFolgaDoApp = std::chrono::milliseconds(600); // tempo para o app subir a janela por conta própria

  // só o navegador em si; os sites instalados ("chrome-<id>-Default") são apps como os outros
  bool ehNavegador(std::string_view app) {
    constexpr std::array kNavegadores = {"google-chrome", "google chrome", "google-chrome-stable", "com.google.chrome",
                                         "chromium", "chromium-browser", "org.chromium.chromium"};
    return std::ranges::any_of(kNavegadores, [&](std::string_view n) { return app == n; });
  }

  std::string chaveDoApp(std::string_view desktopEntry, std::string_view nome) {
    std::string app = StringUtils::toLower(std::string(desktopEntry.empty() ? nome : desktopEntry));
    if (app.ends_with(".desktop")) {
      app.resize(app.size() - std::string_view(".desktop").size());
    }
    return app;
  }

  std::vector<std::string> pedacos(std::string_view texto, std::string_view cortes) {
    std::vector<std::string> saida;
    while (!texto.empty()) {
      const auto fim = std::min(texto.find_first_of(cortes), texto.size());
      if (fim > 0) {
        saida.push_back(StringUtils::toLower(std::string(texto.substr(0, fim))));
      }
      texto.remove_prefix(std::min(fim + 1, texto.size()));
    }
    return saida;
  }
}

bool norvald::avisoPedeJanela(std::string_view chave, std::string_view rotulo) {
  if (chave == "default") {
    return true;
  }
  constexpr std::array kPalavras = {"abrir", "ver", "mostrar", "exibir", "responder", "ir",
                                    "open", "view", "show", "reply", "go"};
  const std::string texto = StringUtils::toLower(std::string(rotulo));
  const std::string primeira = texto.substr(0, texto.find_first_of(" .:"));
  return std::ranges::any_of(kPalavras, [&](std::string_view p) { return primeira == p; });
}

std::string norvald::appDoAviso(const Notification& aviso) {
  std::string app = chaveDoApp(aviso.desktopEntry.value_or(""), aviso.appName);
  return ehNavegador(app) ? std::string{} : app;
}

const DesktopEntry* norvald::appDoSite(std::string_view endereco, std::span<const DesktopEntry> apps) {
  const auto partes = pedacos(endereco, ".:");
  if (partes.size() < 2) {
    return nullptr;
  }
  for (const auto& app : apps) {
    // o .desktop que o Chrome cria só tem o número do app; o nome é que diz o site ("Apple Music" ↔ music.apple.com)
    const auto palavras = pedacos(app.name, " -");
    if (app.execLower.contains("--app-id=") && !palavras.empty()
        && std::ranges::all_of(palavras, [&](const std::string& p) { return std::ranges::contains(partes, p); })) {
      return &app;
    }
  }
  return nullptr;
}

void norvald::vestirAvisoDeSite(NotificationRequest& aviso, std::span<const DesktopEntry> apps) {
  if (!ehNavegador(chaveDoApp(aviso.desktopEntry.value_or(""), aviso.appName))) {
    return;
  }
  const auto fim = aviso.body.find('\n');
  const DesktopEntry* app = appDoSite(std::string_view(aviso.body).substr(0, fim), apps);
  if (app == nullptr) {
    return;
  }
  aviso.appName = app->name;
  aviso.desktopEntry = app->id;
  if (aviso.iconIsAppIcon) { // é o logo do Chrome; a foto do contato vem por outro caminho e fica
    aviso.icon = app->icon;
  }
  for (std::size_t i = 0; i + 1 < aviso.actions.size(); i += 2) {
    if (aviso.actions[i] == "settings") { // abre os ajustes do Chrome, não algo do app
      aviso.actions.erase(aviso.actions.begin() + i, aviso.actions.begin() + i + 2);
      break;
    }
  }
  const auto texto = fim == std::string::npos ? fim : aviso.body.find_first_not_of('\n', fim);
  aviso.body = texto == std::string::npos ? std::string{} : aviso.body.substr(texto);
}

std::string norvald::comandoDoAviso(const Notification& aviso) {
  if (aviso.origin != NotificationOrigin::Internal) {
    return {};
  }
  const auto e = [&](const char* chave) { return aviso.appName == i18n::tr(chave); };
  if (aviso.appName == "Motor") return "settings-open motor";
  if (aviso.appName == "Cofre") return "settings-open vault";
  if (e("notifications.internal.calendar")) return "agenda-open";
  if (e("notifications.internal.battery") || e("notifications.internal.battery-device")) return "settings-open power";
  if (e("notifications.internal.bluetooth")) return "settings-open bluetooth";
  if (e("notifications.internal.network")) return "settings-open network";
  return {};
}

bool norvald::AvisoJanela::temOrigem(const Notification& aviso) const {
  if (aviso.origin == NotificationOrigin::Internal) {
    return !comandoDoAviso(aviso).empty();
  }
  const std::string app = chaveDoApp(aviso.desktopEntry.value_or(""), aviso.appName);
  return !app.empty()
      && (app_identity::findDesktopEntryExact(app, desktopEntries()).has_value()
          || !m_platform.windowsForApp(app, app).empty());
}

void norvald::AvisoJanela::abrirOrigem(const Notification& aviso) {
  if (aviso.origin == NotificationOrigin::Internal) {
    if (const std::string comando = comandoDoAviso(aviso); !comando.empty()) {
      m_executar(comando);
    }
    return;
  }
  const std::string app = chaveDoApp(aviso.desktopEntry.value_or(""), aviso.appName);
  const auto entrada = app_identity::findDesktopEntryExact(app, desktopEntries());
  for (const std::string& id : {app, entrada.has_value() ? entrada->startupWmClassLower : std::string{}}) {
    if (!id.empty() && !m_platform.windowsForApp(id, id).empty()) {
      m_platform.activateToplevelForAppId(id);
      return;
    }
  }
  if (entrada.has_value()) {
    m_abrir(*entrada);
  }
}

void norvald::AvisoJanela::acaoFeita(const Notification& aviso, const std::string& chave) {
  std::string rotulo;
  for (std::size_t i = 0; i + 1 < aviso.actions.size(); i += 2) {
    if (aviso.actions[i] == chave) {
      rotulo = aviso.actions[i + 1];
    }
  }
  const std::string app = appDoAviso(aviso);
  if (app.empty() || !avisoPedeJanela(chave, rotulo)) {
    return;
  }
  const auto antes = m_platform.activeToplevel();
  m_espera.start(kFolgaDoApp, [this, app, antes = antes.has_value() ? antes->handle : nullptr] {
    const auto agora = m_platform.activeToplevel();
    // outra janela subiu: o app cuidou disso (ou o dono já foi para outro lugar)
    if (agora.has_value() && agora->handle != antes) {
      return;
    }
    m_platform.activateToplevelForAppId(app);
  });
}
