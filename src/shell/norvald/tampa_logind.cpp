#include "shell/norvald/tampa_logind.h"

#include <fstream>
#include <sstream>

namespace norvald {

  namespace {

    std::string_view aparar(std::string_view s) {
      while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
      while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.remove_suffix(1);
      return s;
    }

    const char* texto(AcaoTampa a) { return a == AcaoTampa::Ignorar ? "ignore" : "suspend"; }

  } // namespace

  TampaLogind::TampaLogind(std::string arquivo) : m_arquivo(std::move(arquivo)) {}

  ConfigTampa TampaLogind::interpretar(std::string_view conteudo) {
    ConfigTampa cfg;
    bool naSecao = false;
    std::size_t pos = 0;
    while (pos <= conteudo.size()) {
      auto fim = conteudo.find('\n', pos);
      if (fim == std::string_view::npos) fim = conteudo.size();
      const auto l = aparar(conteudo.substr(pos, fim - pos));
      pos = fim + 1;
      if (l.empty() || l.front() == '#' || l.front() == ';') continue;
      if (l.front() == '[') {
        naSecao = l == "[Login]";
        continue;
      }
      const auto igual = l.find('=');
      if (!naSecao || igual == std::string_view::npos) continue;
      const auto chave = aparar(l.substr(0, igual));
      const auto valor = aparar(l.substr(igual + 1));
      const auto acao = valor == "ignore" ? AcaoTampa::Ignorar : AcaoTampa::Suspender;
      if (chave == "HandleLidSwitch") cfg.aoFechar = acao;
      else if (chave == "HandleLidSwitchDocked") cfg.comMonitor = acao;
    }
    return cfg;
  }

  std::string TampaLogind::gerar(const ConfigTampa& cfg) {
    std::ostringstream o;
    o << "# Norvald OS: tampa do notebook (Central > Energia e Telas). Gerado pela casca; mudar pela Central.\n"
      << "[Login]\n"
      << "HandleLidSwitch=" << texto(cfg.aoFechar) << "\n"
      << "HandleLidSwitchExternalPower=" << texto(cfg.aoFechar) << "\n"
      << "HandleLidSwitchDocked=" << texto(cfg.comMonitor) << "\n";
    return o.str();
  }

  ConfigTampa TampaLogind::ler() const {
    std::ifstream f(m_arquivo);
    if (!f) return ConfigTampa{};
    std::stringstream ss;
    ss << f.rdbuf();
    return interpretar(ss.str());
  }

  std::vector<std::string> TampaLogind::prepararAplicacao(const ConfigTampa& cfg, const std::string& tmpDir) const {
    const std::string tmp = tmpDir + "/norvald-tampa.conf";
    {
      std::ofstream o(tmp, std::ios::trunc);
      o << gerar(cfg);
      if (!o) return {};
    }
    // HUP é como o logind relê a configuração sem derrubar a sessão (logind.conf(5))
    return {"pkexec", "sh", "-c",
            "install -D -m644 \"$1\" \"$2\" && systemctl kill -s HUP systemd-logind", "sh", tmp, m_arquivo};
  }

} // namespace norvald
