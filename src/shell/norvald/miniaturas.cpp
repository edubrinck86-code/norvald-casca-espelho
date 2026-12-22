#include "shell/norvald/miniaturas.h"

#include "core/deferred_call.h"
#include "system/process.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <format>
#include <mutex>
#include <set>
#include <system_error>

namespace fs = std::filesystem;

namespace norvald {

  namespace {

    std::string minusculo(std::string s) {
      std::ranges::transform(s, s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
      return s;
    }

    // FNV-1a de 64 bits: estável entre execuções (std::hash não garante), suficiente para nome de cache
    std::uint64_t fnv(const std::string& s) {
      std::uint64_t h = 1469598103934665603ULL;
      for (const unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ULL;
      }
      return h;
    }

    long long dataDe(const fs::path& p) {
      std::error_code ec;
      const auto t = fs::last_write_time(p, ec);
      if (ec) return 0;
      const auto sys = std::chrono::clock_cast<std::chrono::system_clock>(t);
      return std::chrono::duration_cast<std::chrono::seconds>(sys.time_since_epoch()).count();
    }

    std::mutex& trava() {
      static std::mutex m;
      return m;
    }
    std::set<std::string>& emAndamento() {
      static std::set<std::string> s;
      return s;
    }

  } // namespace

  Miniaturas::Tipo Miniaturas::tipoDe(const fs::path& arquivo) {
    const auto ext = minusculo(arquivo.extension().string());
    if (ext == ".pdf") return Tipo::Pdf;
    if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".webp" || ext == ".gif") return Tipo::Imagem;
    return Tipo::Nenhuma;
  }

  std::string Miniaturas::nomeNoCache(const std::string& caminho, std::uintmax_t tamanho, long long dataSegundos,
                                      int lado) {
    return std::format("{:016x}-{}.png", fnv(std::format("{}|{}|{}", caminho, tamanho, dataSegundos)), lado);
  }

  fs::path Miniaturas::pastaDoCache() {
    if (const char* x = std::getenv("XDG_CACHE_HOME"); x != nullptr && *x != '\0') {
      return fs::path(x) / "norvald/miniaturas";
    }
    const char* h = std::getenv("HOME");
    return fs::path(h != nullptr ? h : "/tmp") / ".cache/norvald/miniaturas";
  }

  namespace {
    fs::path destinoDe(const fs::path& arquivo, int lado) {
      std::error_code ec;
      const auto tam = fs::file_size(arquivo, ec);
      return Miniaturas::pastaDoCache() / Miniaturas::nomeNoCache(arquivo.string(), ec ? 0 : tam, dataDe(arquivo), lado);
    }
  } // namespace

  std::optional<fs::path> Miniaturas::pronta(const fs::path& arquivo, int lado) {
    switch (tipoDe(arquivo)) {
    case Tipo::Imagem: return arquivo;
    case Tipo::Pdf: {
      const auto d = destinoDe(arquivo, lado);
      std::error_code ec;
      if (fs::exists(d, ec) && fs::file_size(d, ec) > 0) return d;
      return std::nullopt;
    }
    case Tipo::Nenhuma: break;
    }
    return std::nullopt;
  }

  void Miniaturas::pedir(const fs::path& arquivo, int lado, std::function<void()> aoFicar) {
    if (tipoDe(arquivo) != Tipo::Pdf || pronta(arquivo, lado).has_value()) return;
    const auto destino = destinoDe(arquivo, lado);
    {
      std::lock_guard g(trava());
      if (!emAndamento().insert(destino.string()).second) return;
    }
    std::error_code ec;
    fs::create_directories(destino.parent_path(), ec);
    // pdftoppm escreve <raiz>.png com -singlefile; escreve ao lado e renomeia, para nunca mostrar meia imagem
    const auto raiz = destino.string() + ".parcial";
    process::RunCallbacks cb;
    cb.onExit = [destino, raiz, aoFicar = std::move(aoFicar)](process::RunResult r) {
      std::error_code e;
      if (r.exitCode == 0) fs::rename(raiz + ".png", destino, e);
      {
        std::lock_guard g(trava());
        emAndamento().erase(destino.string());
      }
      if (r.exitCode == 0 && !e && aoFicar) DeferredCall::callLater(aoFicar);
    };
    const bool ok = process::runAsync(
        std::vector<std::string>{"pdftoppm", "-png", "-singlefile", "-f", "1", "-l", "1", "-scale-to",
                                 std::to_string(lado), arquivo.string(), raiz},
        std::move(cb));
    if (!ok) {
      std::lock_guard g(trava());
      emAndamento().erase(destino.string());
    }
  }

} // namespace norvald
