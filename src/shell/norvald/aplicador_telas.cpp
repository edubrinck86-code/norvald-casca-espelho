#include "shell/norvald/aplicador_telas.h"

#include "system/process.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace norvald::telas {

  namespace fs = std::filesystem;

  AplicadorTelas::AplicadorTelas(std::string arquivoKanshi) : m_arquivo(std::move(arquivoKanshi)) {
    if (m_arquivo.empty()) {
      const char* h = std::getenv("HOME");
      m_arquivo = std::string(h != nullptr ? h : "") + "/.config/kanshi/config";
    }
  }

  std::vector<Monitor> AplicadorTelas::ler() const {
    const auto r = process::runSyncWithTimeout({"wlr-randr"}, std::chrono::milliseconds(1500));
    return r ? lerWlrRandr(r.out) : std::vector<Monitor>{};
  }

  bool AplicadorTelas::mostrar(const std::vector<SaidaKanshi>& saidas) const {
    return !saidas.empty() && process::runSyncWithTimeout(argsWlrRandr(saidas), std::chrono::milliseconds(4000));
  }

  void AplicadorTelas::guardar(const std::vector<SaidaKanshi>& plano, bool temInterno) const {
    if (gravarKanshi(perfisDoPlano(plano, temInterno))) {
      recarregarKanshi();
    }
  }

  void AplicadorTelas::voltar(const std::vector<SaidaKanshi>& antes) const {
    const auto agora = estadoAtual(ler());
    const bool mesmas = std::ranges::is_permutation(agora, antes, {}, &SaidaKanshi::nome, &SaidaKanshi::nome);
    if (!mesmas || !mostrar(antes)) {
      recarregarKanshi();
    }
  }

  namespace {

    std::string noLocalBin(const char* nome) {
      const char* h = std::getenv("HOME");
      return std::string(h != nullptr ? h : "") + "/.local/bin/" + nome;
    }

  } // namespace

  bool AplicadorTelas::espelhoDisponivel() const {
    std::error_code ec;
    return fs::exists(noLocalBin("norvald-espelho"), ec) && fs::exists(noLocalBin("wl-mirror"), ec);
  }

  bool AplicadorTelas::espelhando() const {
    return static_cast<bool>(process::runSyncWithTimeout(
        {"systemctl", "--user", "is-active", "--quiet", "norvald-espelho-tela"}, std::chrono::milliseconds(1500)));
  }

  // sem esperar: o script chama "noctalia msg", que a própria casca só atende se não estiver parada nele
  void AplicadorTelas::espelhar(bool ligar) const {
    (void)process::runAsync(std::vector<std::string>{noLocalBin("norvald-espelho"), ligar ? "liga" : "desliga"});
  }

  bool AplicadorTelas::gravarKanshi(const std::vector<PerfilKanshi>& perfis) const {
    std::string texto;
    {
      std::ifstream f(m_arquivo);
      std::stringstream ss;
      ss << f.rdbuf();
      texto = ss.str();
    }
    std::error_code ec;
    fs::create_directories(fs::path(m_arquivo).parent_path(), ec);
    // a cópia do arquivo de antes da primeira vez que a tela mexeu
    const fs::path copia = m_arquivo + ".antes-norvald";
    if (!texto.empty() && !fs::exists(copia, ec)) {
      std::ofstream(copia) << texto;
    }
    if (texto.empty()) {
      texto = "# Norvald OS: perfis de tela gravados por Configurações › Telas.\n";
    }
    for (const auto& p : perfis) {
      texto = substituirPerfil(texto, p);
    }
    std::ofstream f(m_arquivo, std::ios::trunc);
    f << texto;
    return !f.fail();
  }

  // O kanshi 1.5 (Debian 13) não traz o kanshictl; ele relê o arquivo no SIGHUP. Se por qualquer motivo o sinal o
  // matar, sobe de novo, porque sem ele um monitor que entra não ganha perfil.
  void AplicadorTelas::recarregarKanshi() const {
    if (!process::runSync({"pgrep", "-x", "kanshi"})) {
      return;
    }
    (void)process::runSync({"pkill", "-HUP", "-x", "kanshi"});
    if (!process::runSync({"pgrep", "-x", "kanshi"})) {
      (void)process::runAsync({"kanshi"});
    }
  }

} // namespace norvald::telas
