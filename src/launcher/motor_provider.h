#pragma once

// Norvald OS (14/12/2026): documentos dos trabalhos no lançador, direto da porta do motor (127.0.0.1:8794).
// Era o plugin norvald/motor (documentos.luau, 13/12); virou nativo pela regra de 13/12: nada visível em plugin.
// A casca não lê o banco do motor: pergunta à porta, como o plugin fazia.

#include "core/timer_manager.h"
#include "launcher/launcher_provider.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

class HttpClient;

class MotorProvider : public LauncherProvider {
public:
  explicit MotorProvider(HttpClient* http);
  ~MotorProvider() override;

  std::string_view defaultPrefix() const override { return "m"; }
  std::string_view id() const override { return "motor"; }
  std::string displayName() const override { return "Documentos"; }
  std::string_view defaultGlyphName() const override { return "file-text"; }
  // Cmd+Espaço: os documentos aparecem junto com os apps
  bool defaultIncludeInGlobalSearch() const override { return true; }
  bool isDynamic() const override { return true; }
  void setResultsChangedCallback(std::function<void()> callback) override { m_aoMudar = std::move(callback); }

  void reset() override;
  std::vector<LauncherResult> query(std::string_view text) const override;
  bool activate(const LauncherResult& result) override;

private:
  void buscar(const std::string& texto) const;

  HttpClient* m_http = nullptr;
  std::function<void()> m_aoMudar;

  // query() é const mas guarda o cache assíncrono (mesmo desenho do provedor de plugin)
  mutable std::vector<LauncherResult> m_cache;
  mutable std::string m_respondida;
  mutable std::string m_pedida;
  mutable std::string m_pendente;
  mutable Timer m_espera;
  std::shared_ptr<bool> m_vivo = std::make_shared<bool>(true);
};
