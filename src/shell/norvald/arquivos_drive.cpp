#include "shell/norvald/arquivos_drive.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <unistd.h>

namespace fs = std::filesystem;

namespace norvald {

  namespace {
    std::string lerArquivo(const fs::path& p) {
      std::ifstream in(p);
      return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    }

    std::string aparar(std::string s) {
      const auto ini = s.find_first_not_of(" \t\r");
      if (ini == std::string::npos) return {};
      return s.substr(ini, s.find_last_not_of(" \t\r") - ini + 1);
    }

    // /proc/self/mounts escreve espaço como \040, tab como \011, etc.
    std::string desescapar(std::string_view s) {
      std::string r;
      for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 3 < s.size() && s[i + 1] >= '0' && s[i + 1] <= '7' && s[i + 2] >= '0' &&
            s[i + 2] <= '7' && s[i + 3] >= '0' && s[i + 3] <= '7') {
          r += static_cast<char>(((s[i + 1] - '0') << 6) | ((s[i + 2] - '0') << 3) | (s[i + 3] - '0'));
          i += 3;
        } else {
          r += s[i];
        }
      }
      return r;
    }
  } // namespace

  std::vector<std::string> ArquivosDrive::remotesDrive(std::string_view rcloneConf) {
    std::vector<std::string> r;
    std::istringstream in{std::string(rcloneConf)};
    std::string linha;
    std::string atual;
    while (std::getline(in, linha)) {
      linha = aparar(linha);
      if (linha.size() > 2 && linha.front() == '[' && linha.back() == ']') {
        atual = linha.substr(1, linha.size() - 2);
      } else if (!atual.empty() && linha.starts_with("type")) {
        const auto eq = linha.find('=');
        if (eq != std::string::npos && aparar(linha.substr(eq + 1)) == "drive") r.push_back(atual);
      }
    }
    return r;
  }

  std::vector<fs::path> ArquivosDrive::montagensRclone(std::string_view mounts,
                                                       const std::vector<std::string>& remotesDrive) {
    std::vector<fs::path> doDrive;
    std::istringstream in{std::string(mounts)};
    std::string linha;
    while (std::getline(in, linha)) {
      std::istringstream campos(linha);
      std::string fonte, ponto, tipo;
      if (!(campos >> fonte >> ponto >> tipo) || tipo != "fuse.rclone") continue;
      fonte = desescapar(fonte);
      const std::string remote = fonte.substr(0, fonte.find(':'));
      // montagem de outro tipo de remote (S3, etc.) nunca vira "Google Drive"
      if (std::ranges::find(remotesDrive, remote) != remotesDrive.end()) doDrive.push_back(desescapar(ponto));
    }
    return doDrive;
  }

  std::vector<fs::path> ArquivosDrive::montagensGvfs(const fs::path& gvfs) {
    std::vector<fs::path> r;
    std::error_code ec;
    if (gvfs.empty()) return r;
    for (fs::directory_iterator it(gvfs, fs::directory_options::skip_permission_denied, ec), fim; !ec && it != fim;
         it.increment(ec)) {
      if (it->path().filename().string().starts_with("google-drive:")) r.push_back(it->path());
    }
    std::ranges::sort(r);
    return r;
  }

  DriveResolvido ArquivosDrive::resolver(std::string_view mounts, std::string_view rcloneConf, const fs::path& gvfs) {
    const auto rc = montagensRclone(mounts, remotesDrive(rcloneConf));
    if (!rc.empty()) return {rc.front(), {}};
    const auto gv = montagensGvfs(gvfs);
    if (!gv.empty()) return {gv.front(), {}};
    return {{}, std::string(kAvisoDesconectado)};
  }

  DriveResolvido ArquivosDrive::resolverDoSistema() {
    const char* home = std::getenv("HOME");
    const char* run = std::getenv("XDG_RUNTIME_DIR");
    const fs::path conf = fs::path(home != nullptr ? home : "") / ".config/rclone/rclone.conf";
    const fs::path gvfs = run != nullptr ? fs::path(run) / "gvfs" : fs::path();
    return resolver(lerArquivo("/proc/self/mounts"), lerArquivo(conf), gvfs);
  }

} // namespace norvald
