#include "shell/norvald/aplicador_telas.h"

#include "system/process.h"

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

  bool AplicadorTelas::aplicar(const std::vector<Monitor>& atuais, const Mudanca& mudanca) const {
    const auto plano = planejar(atuais, mudanca);
    if (plano.empty()) {
      return false;
    }
    const auto r = process::runSyncWithTimeout(argsWlrRandr(plano), std::chrono::milliseconds(4000));
    if (!r) {
      return false;
    }
    bool temInterno = false;
    for (const auto& m : atuais) {
      temInterno = temInterno || (m.interno() && m.ativo);
    }
    if (gravarKanshi(perfisDoPlano(plano, temInterno))) {
      recarregarKanshi();
    }
    return true;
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
