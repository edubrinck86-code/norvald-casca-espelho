#pragma once

#include "apps/ficha_app.h"
#include "config/config_poll_source.h"
#include "config/config_service.h"
#include "dbus/session_bus.h"
#include "dbus/session_bus_poll_source.h"
#include "net/http_client.h"
#include "net/http_client_poll_source.h"
#include "security/secret_store.h"
#include "security/storage_key_provider.h"
#include "theme/theme_service.h"

#include <vector>

class PollSource;

namespace norvald::apps {

  // O que todo app usa sem precisar de tela. A aparência vem dos ajustes da casca do Norvald, só leitura: trocar o
  // tema muda os apps junto. O que o app grava fica na pasta dele, para dois programas não escreverem no mesmo arquivo.
  struct NucleoApp {
    explicit NucleoApp(const FichaApp& ficha);
    ~NucleoApp();
    NucleoApp(const NucleoApp&) = delete;
    NucleoApp& operator=(const NucleoApp&) = delete;

    [[nodiscard]] std::vector<PollSource*> fontes();

    ConfigService config;
    HttpClient http;
    SessionBus barramento;
    security::SecretStore segredos;
    security::StorageKeyProvider chaveDoDisco{segredos};
    noctalia::theme::ThemeService tema{config, http};

  private:
    ConfigPollSource m_fonteConfig{config};
    HttpClientPollSource m_fonteHttp{http};
    SessionBusPollSource m_fonteBarramento{barramento};
  };

  // ~/.local/state/<id>
  [[nodiscard]] std::filesystem::path pastaDoApp(const FichaApp& ficha);

} // namespace norvald::apps
