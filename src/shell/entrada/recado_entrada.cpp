#include "shell/entrada/recado_entrada.h"

#include <fstream>
#include <pwd.h>
#include <sstream>
#include <string_view>
#include <system_error>
#include <unistd.h>

namespace norvald::entrada {

  namespace {
    namespace fs = std::filesystem;
    constexpr const char* kIni = "aparencia.ini";
    constexpr const char* kFundo = "fundo";
    constexpr std::uintmax_t kMaiorFundo = 64ULL * 1024 * 1024;

    std::string conteudo(const fs::path& arquivo) {
      std::ifstream f(arquivo);
      std::ostringstream s;
      s << f.rdbuf();
      return s.str();
    }

    bool umaLinha(const std::string& s) { return s.find_first_of("\r\n") == std::string::npos; }

    bool copiarFundo(const fs::path& origem, const fs::path& destino) {
      std::error_code ec;
      const auto tamanho = fs::file_size(origem, ec);
      if (ec || tamanho > kMaiorFundo) {
        return false;
      }
      const auto quando = fs::last_write_time(origem, ec);
      std::error_code semCopia;
      if (fs::file_size(destino, semCopia) == tamanho && fs::last_write_time(destino, semCopia) == quando && !semCopia) {
        return true;
      }
      fs::path novo = destino;
      novo += ".novo";
      fs::copy_file(origem, novo, fs::copy_options::overwrite_existing, ec);
      if (!ec) {
        // o papel pode ser 0600 na casa da pessoa; aqui quem lê é o _greetd
        fs::permissions(
            novo, fs::perms::owner_read | fs::perms::owner_write | fs::perms::group_read | fs::perms::others_read, ec
        );
      }
      if (!ec) {
        fs::last_write_time(novo, quando, ec);
      }
      if (!ec) {
        fs::rename(novo, destino, ec);
      }
      return !ec;
    }
  } // namespace

  bool RecadoEntrada::gravar(const fs::path& pasta, const RecadoEntrada& r) {
    std::error_code ec;
    if (pasta.empty() || !fs::is_directory(pasta, ec) || !umaLinha(r.surfaceTint) || !umaLinha(r.accent)) {
      return false;
    }
    bool certo = true;
    if (!r.fundo.empty()) {
      certo = copiarFundo(r.fundo, pasta / kFundo);
    }
    const std::string texto = std::string("modo=") + (r.claro ? "claro" : "escuro") + "\nsurface_tint=" + r.surfaceTint
        + "\naccent=" + r.accent + "\n";
    if (conteudo(pasta / kIni) == texto) {
      return certo;
    }
    const fs::path novo = pasta / "aparencia.ini.novo";
    {
      std::ofstream f(novo, std::ios::trunc);
      f << texto;
      if (!f.flush()) {
        return false;
      }
    }
    fs::rename(novo, pasta / kIni, ec);
    return certo && !ec;
  }

  std::optional<RecadoEntrada> RecadoEntrada::ler(const fs::path& pasta) {
    std::ifstream f(pasta / kIni);
    RecadoEntrada r;
    bool temModo = false;
    for (std::string linha; std::getline(f, linha);) {
      if (linha == "modo=claro" || linha == "modo=escuro") {
        r.claro = linha == "modo=claro";
        temModo = true;
      } else if (linha.starts_with("surface_tint=")) {
        r.surfaceTint = linha.substr(13);
      } else if (linha.starts_with("accent=")) {
        r.accent = linha.substr(7);
      }
    }
    if (!temModo) {
      return std::nullopt;
    }
    std::error_code ec;
    const fs::path fundo = pasta / kFundo;
    if (fs::is_regular_file(fundo, ec) && fs::file_size(fundo, ec) <= kMaiorFundo && !ec) {
      r.fundo = fundo.string();
    }
    return r;
  }

  std::string RecadoEntrada::fundoDoModo(const std::string& fundo, bool claro) {
    constexpr std::string_view kEscuro = "-escuro";
    const fs::path este(fundo);
    std::string nome = este.stem().string();
    const bool ehEscuro = nome.ends_with(kEscuro);
    if (fundo.empty() || ehEscuro != claro) {
      return fundo;
    }
    if (ehEscuro) {
      nome.resize(nome.size() - kEscuro.size());
    } else {
      nome += kEscuro;
    }
    const fs::path par = este.parent_path() / (nome + este.extension().string());
    std::error_code ec;
    return fs::is_regular_file(par, ec) ? par.string() : fundo;
  }

  fs::path RecadoEntrada::minhaPasta() {
    const passwd* eu = ::getpwuid(::getuid());
    return eu != nullptr && eu->pw_name != nullptr ? fs::path(kPasta) / eu->pw_name : fs::path{};
  }

} // namespace norvald::entrada
