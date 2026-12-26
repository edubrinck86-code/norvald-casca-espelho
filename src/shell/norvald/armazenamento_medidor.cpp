#include "shell/norvald/armazenamento_medidor.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <sys/stat.h>
#include <sys/statvfs.h>

namespace norvald {

  namespace fs = std::filesystem;

  std::uint64_t ArmazenamentoMedidor::tamanho(const std::string& caminho) {
    struct stat st{};
    if (::lstat(caminho.c_str(), &st) != 0) {
      return 0;
    }
    // st_blocks é sempre em unidades de 512 bytes
    std::uint64_t soma = static_cast<std::uint64_t>(st.st_blocks) * 512U;
    if (!S_ISDIR(st.st_mode)) {
      return soma;
    }
    std::error_code ec;
    fs::recursive_directory_iterator it(caminho, fs::directory_options::skip_permission_denied, ec);
    const fs::recursive_directory_iterator fim;
    while (!ec && it != fim) {
      struct stat f{};
      if (::lstat(it->path().c_str(), &f) == 0) {
        soma += static_cast<std::uint64_t>(f.st_blocks) * 512U;
      }
      it.increment(ec);
      if (ec) {
        // erro no meio da árvore: devolve o parcial, melhor que travar a tela
        break;
      }
    }
    return soma;
  }

  UsoDoDisco ArmazenamentoMedidor::usoDoDisco(const std::string& caminho) {
    struct statvfs sv{};
    if (::statvfs(caminho.c_str(), &sv) != 0 || sv.f_frsize == 0) {
      return {};
    }
    return {.total = static_cast<std::uint64_t>(sv.f_blocks) * sv.f_frsize,
            .livre = static_cast<std::uint64_t>(sv.f_bavail) * sv.f_frsize};
  }

  std::string ArmazenamentoMedidor::formatar(std::uint64_t bytes) {
    const char* unidades[] = {"B", "KB", "MB", "GB", "TB"};
    double v = static_cast<double>(bytes);
    int u = 0;
    // 999,96 KB arredonda para 1000,0: já é 1 MB
    while (v >= 999.95 && u < 4) {
      v /= 1000.0;
      ++u;
    }
    char b[32];
    // "12 KB", não "12,0 KB"
    if (u == 0 || v >= 99.95 || std::abs(v - std::round(v)) < 0.05) {
      std::snprintf(b, sizeof b, "%.0f %s", v, unidades[u]);
    } else {
      std::snprintf(b, sizeof b, "%.1f %s", v, unidades[u]);
    }
    std::string s = b;
    if (const auto p = s.find('.'); p != std::string::npos) {
      s[p] = ',';
    }
    return s;
  }

} // namespace norvald
