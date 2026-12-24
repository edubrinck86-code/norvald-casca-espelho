#include "shell/norvald/apps_esquecidos_logica.h"

namespace norvald {

  std::vector<AppsEsquecidosLogica::Observado> AppsEsquecidosLogica::porApp(const std::vector<Observado>& janelas) {
    std::map<int, Observado> apps;
    for (const auto& j : janelas) {
      if (j.pid <= 1) continue;
      auto& a = apps[j.pid];
      a.pid = j.pid;
      a.aVista = a.aVista || j.aVista;
      a.poupado = a.poupado || j.poupado;
    }
    std::vector<Observado> r;
    for (const auto& [pid, a] : apps) r.push_back(a);
    return r;
  }

  std::vector<int> AppsEsquecidosLogica::vencidos(const std::vector<Observado>& apps, std::chrono::seconds agora) {
    std::map<int, Sumico> novo;
    std::vector<int> r;
    for (const auto& a : apps) {
      if (a.aVista || a.poupado) continue;
      const auto antes = m_escondidos.find(a.pid);
      const Sumico s = antes != m_escondidos.end() ? antes->second : Sumico{.desde = agora};
      novo.emplace(a.pid, s);
      if (!s.cedeu && agora - s.desde >= kPrazo) r.push_back(a.pid);
    }
    m_escondidos = std::move(novo); // fechou ou voltou à vista: a conta recomeça
    return r;
  }

  void AppsEsquecidosLogica::cedeu(int pid) {
    if (const auto it = m_escondidos.find(pid); it != m_escondidos.end()) it->second.cedeu = true;
  }

  bool AppsEsquecidosLogica::poupar(std::string_view app) {
    // o id do WhatsApp instalado pelo Chrome (o mesmo do norvald-whatsapp.desktop)
    return app.contains("hnpfjngllnobngcgfapefoaidbinmjnm") || app.contains("whatsapp");
  }

  bool AppsEsquecidosLogica::apertado(long long disponivelKb, long long totalKb) {
    return totalKb > 0 && disponivelKb >= 0 && disponivelKb * 100 < totalKb * 35;
  }

  bool AppsEsquecidosLogica::grupoDeApp(std::string_view grupo) {
    const auto p = grupo.find("/app.slice/");
    return p != std::string_view::npos && !grupo.contains("..") &&
        (grupo.ends_with(".scope") || grupo.ends_with(".service")) && !grupo.contains("norvald-");
  }

} // namespace norvald
