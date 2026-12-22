#include "shell/norvald/idioma_sistema.h"

#include "shell/norvald/data_hora.h"
#include "system/process.h"

#include <algorithm>
#include <chrono>
#include <sstream>
#include <unordered_map>

namespace norvald {

  namespace {

    std::string aparar(std::string s) {
      const auto a = s.find_first_not_of(" \t");
      if (a == std::string::npos) return {};
      const auto b = s.find_last_not_of(" \t\r");
      return s.substr(a, b - a + 1);
    }

    // "pt_BR.UTF-8" → "pt_BR"
    std::string semCodificacao(const std::string& v) {
      return v.substr(0, v.find_first_of(".@"));
    }

  } // namespace

  const std::vector<OpcaoIdioma>& IdiomaSistema::opcoes() {
    static const std::vector<OpcaoIdioma> o = {
        {"pt_BR", "Português (Brasil)"}, {"en_US", "English (US)"}, {"es_ES", "Español"},
        {"fr_FR", "Français"},           {"de_DE", "Deutsch"}};
    return o;
  }

  std::vector<OpcaoIdioma> IdiomaSistema::disponiveis(std::string_view saidaLocaleA) {
    std::vector<std::string> tem;
    std::istringstream in{std::string(saidaLocaleA)};
    for (std::string l; std::getline(in, l);) tem.push_back(aparar(l));
    std::vector<OpcaoIdioma> r;
    for (const auto& o : opcoes()) {
      if (std::ranges::find(tem, o.codigo + ".utf8") != tem.end() || std::ranges::find(tem, o.codigo + ".UTF-8") != tem.end()) {
        r.push_back(o);
      }
    }
    return r;
  }

  EscolhaLocale IdiomaSistema::interpretarStatus(std::string_view texto) {
    std::unordered_map<std::string, std::string> v;
    std::istringstream in{std::string(texto)};
    bool dentro = false;
    for (std::string bruta; std::getline(in, bruta);) {
      std::string l = aparar(bruta);
      if (l.rfind("System Locale:", 0) == 0) {
        dentro = true;
        l = aparar(l.substr(14));
      } else if (dentro && (l.rfind("LC_", 0) == 0 || l.rfind("LANG", 0) == 0)) {
        // linha de continuação da mesma lista
      } else {
        dentro = false;
      }
      if (!dentro) continue;
      const auto eq = l.find('=');
      if (eq != std::string::npos) v[l.substr(0, eq)] = l.substr(eq + 1);
    }
    EscolhaLocale e;
    e.idioma = v.contains("LANG") ? semCodificacao(v["LANG"]) : std::string{};
    e.regional = v.contains("LC_TIME") ? semCodificacao(v["LC_TIME"]) : e.idioma;
    return e;
  }

  std::vector<std::string> IdiomaSistema::montarLista(const EscolhaLocale& e) {
    std::vector<std::string> r = {"LANG=" + e.idioma + ".UTF-8"};
    if (!e.regional.empty() && e.regional != e.idioma) {
      for (const char* k : {"LC_TIME", "LC_NUMERIC", "LC_MONETARY", "LC_MEASUREMENT", "LC_PAPER"}) {
        r.push_back(std::string(k) + "=" + e.regional + ".UTF-8");
      }
    }
    return r;
  }

  std::vector<std::string> IdiomaSistema::comando(const EscolhaLocale& e) {
    const auto lista = montarLista(e);
    std::vector<std::string> c = {"busctl", "--allow-interactive-authorization=true", "call", "org.freedesktop.locale1",
                                  "/org/freedesktop/locale1", "org.freedesktop.locale1", "SetLocale", "asb",
                                  std::to_string(lista.size())};
    c.insert(c.end(), lista.begin(), lista.end());
    c.push_back("true");
    return c;
  }

  EscolhaLocale IdiomaSistema::ler() {
    const auto r = process::runSyncWithTimeout({"localectl", "status"}, std::chrono::milliseconds(1500));
    return r ? interpretarStatus(r.out) : EscolhaLocale{};
  }

  std::vector<OpcaoIdioma> IdiomaSistema::listar() {
    const auto r = process::runSyncWithTimeout({"locale", "-a"}, std::chrono::milliseconds(1500));
    return r ? disponiveis(r.out) : std::vector<OpcaoIdioma>{};
  }

  void IdiomaSistema::aplicar(const EscolhaLocale& e, std::function<void(bool, std::string)> aoTerminar) {
    DataHora::aplicar(comando(e), std::move(aoTerminar));
  }

} // namespace norvald
