#pragma once

// Norvald OS (13/12/2026): a reorganização das Configurações aprovada por ele (norvald-distro/docs/os/AJUSTES-MAPA.md).
// Roda depois que a janela monta a lista de opções da Noctalia e, para cada opção, decide: muda de seção ou de grupo,
// vai para o Modo técnico (só aparece com "Avançado" ligado) ou sai da janela. Sair da janela não apaga o recurso:
// o config.toml continua aceitando a chave.

#include "shell/settings/settings_registry.h"

#include <string>
#include <string_view>
#include <vector>

namespace norvald {

  void reorganizarAjustes(std::vector<settings::SettingEntry>& opcoes);

  // id de seção antiga (ex.: "calendar", vindo de um settings-open) → a seção onde as opções dela moram agora
  std::string secaoAtual(std::string_view id);

} // namespace norvald
