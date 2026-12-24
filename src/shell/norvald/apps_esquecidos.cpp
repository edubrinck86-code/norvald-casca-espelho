#include "shell/norvald/apps_esquecidos.h"

#include "compositors/wayfire/wayfire_pedido.h"
#include "core/log.h"
#include "shell/norvald/sessao_janelas_logica.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <set>
#include <sstream>
#include <thread>
#include <utility>

namespace norvald {

  namespace {

    namespace fs = std::filesystem;
    using namespace std::chrono_literals;

    constexpr Logger kLog("apps_esquecidos");
    constexpr auto kPasso = 60s;
    // mais que 1% de um núcleo no último minuto: está tocando, baixando ou compilando
    constexpr long long kTrabalhandoUs = 600'000;
    constexpr long long kPedaco = 32LL * 1024 * 1024;

    // número depois da palavra-chave num arquivo de linhas "chave valor"; -1 se não há
    long long valorDe(const fs::path& arquivo, const std::string& chave) {
      std::ifstream f(arquivo);
      for (std::string k; f >> k;) {
        long long v = 0;
        if (k == chave && f >> v) return v;
        f.clear();
        f.ignore(4096, '\n');
      }
      return -1;
    }

    std::string grupoDe(int pid) {
      std::ifstream f("/proc/" + std::to_string(pid) + "/cgroup");
      std::string l;
      while (std::getline(f, l)) {
        if (l.starts_with("0::")) return l.substr(3);
      }
      return {};
    }

    // o app e tudo que ele abriu: o Chrome se muda de grupo e deixa as abas no de origem
    std::set<std::string> gruposDe(int pid) {
      std::set<std::string> r;
      std::vector<int> fila{pid};
      for (std::size_t i = 0; i < fila.size() && i < 512; ++i) {
        if (auto g = grupoDe(fila[i]); AppsEsquecidosLogica::grupoDeApp(g)) r.insert(std::move(g));
        const std::string p = std::to_string(fila[i]);
        std::ifstream f("/proc/" + p + "/task/" + p + "/children");
        for (int filho = 0; f >> filho;) fila.push_back(filho);
      }
      return r;
    }

    fs::path pastaDo(const std::string& grupo) { return fs::path("/sys/fs/cgroup" + grupo); }

    long long ocupa(const std::string& grupo) {
      long long v = 0;
      std::ifstream(pastaDo(grupo) / "memory.current") >> v;
      return v;
    }

    void recolher(const std::string& grupo) {
      const long long antes = ocupa(grupo);
      for (long long pedido = 0; pedido < antes / 2; pedido += kPedaco) {
        std::ofstream f(pastaDo(grupo) / "memory.reclaim");
        f << kPedaco << std::flush;
        if (!f) break; // o Linux não achou mais nada frio
      }
      kLog.info("app escondido devolveu {} MB ({})", (antes - ocupa(grupo)) / 1048576, fs::path(grupo).filename().string());
    }

  } // namespace

  void AppsEsquecidos::iniciar() {
    if (std::getenv("WAYFIRE_SOCKET") == nullptr) return;
    m_timer.startRepeating(std::chrono::duration_cast<std::chrono::milliseconds>(kPasso), [this] { passo(); });
  }

  void AppsEsquecidos::passo() {
    const auto o = compositors::wayfire::pedir({{"method", "window-rules/list-outputs"}, {"data", nlohmann::json::object()}});
    if (!o) return;
    const auto v = compositors::wayfire::pedir({{"method", "window-rules/list-views"}, {"data", nlohmann::json::object()}});
    if (!v || !v->is_array()) return;
    const auto saidas = sessao::lerSaidas(*o);
    if (saidas.empty()) return; // telas apagadas: nada está à vista, mas nada foi esquecido

    std::map<std::uint64_t, int> pids;
    for (const auto& j : *v) {
      if (j.is_object() && j.contains("id") && j.contains("pid")) pids[j["id"].get<std::uint64_t>()] = j["pid"].get<int>();
    }
    std::vector<AppsEsquecidosLogica::Observado> janelas;
    for (const auto& j : sessao::lerJanelas(*v, saidas)) {
      const auto s = std::ranges::find(saidas, j.saida, &sessao::Saida::nome);
      const bool aVista = !j.minimizada && s != saidas.end() && s->coluna == j.coluna && s->linha == j.linha;
      janelas.push_back({.pid = pids[j.id], .aVista = aVista, .poupado = AppsEsquecidosLogica::poupar(j.app)});
    }
    const auto apps = AppsEsquecidosLogica::porApp(janelas);
    const auto agora = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now().time_since_epoch());
    const auto vencidos = m_logica.vencidos(apps, agora);
    if (vencidos.empty()) {
      m_cpuAntes.clear();
      return;
    }
    if (!AppsEsquecidosLogica::apertado(valorDe("/proc/meminfo", "MemAvailable:"), valorDe("/proc/meminfo", "MemTotal:"))) return;

    // grupo dividido com outro app (aberto fora da casca) fica como está
    std::map<std::string, int> donos;
    std::map<int, std::set<std::string>> grupos;
    for (const auto& a : apps) {
      grupos[a.pid] = gruposDe(a.pid);
      for (const auto& g : grupos[a.pid]) ++donos[g];
    }
    std::map<std::string, long long> cpu;
    std::vector<std::string> aRecolher;
    for (const int pid : vencidos) {
      bool parado = !grupos[pid].empty();
      for (const auto& g : grupos[pid]) {
        cpu[g] = valorDe(pastaDo(g) / "cpu.stat", "usage_usec");
        const auto antes = m_cpuAntes.find(g);
        // sem medida do minuto anterior não dá para saber se trabalha: espera a próxima volta
        parado = parado && donos[g] == 1 && antes != m_cpuAntes.end() && cpu[g] - antes->second < kTrabalhandoUs;
      }
      if (!parado || m_recolhendo->load()) continue;
      m_logica.cedeu(pid);
      aRecolher.insert(aRecolher.end(), grupos[pid].begin(), grupos[pid].end());
    }
    m_cpuAntes = std::move(cpu);
    if (aRecolher.empty()) return;
    // a escrita só volta quando o Linux termina: fora do fio da tela
    m_recolhendo->store(true);
    std::thread([aRecolher = std::move(aRecolher), recolhendo = m_recolhendo] {
      for (const auto& g : aRecolher) recolher(g);
      recolhendo->store(false);
    }).detach();
  }

} // namespace norvald
