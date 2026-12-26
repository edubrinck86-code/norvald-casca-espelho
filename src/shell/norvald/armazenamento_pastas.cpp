#include "shell/norvald/armazenamento_pastas.h"

#include <cstdlib>
#include <fstream>
#include <sstream>

namespace norvald {

  std::string ArmazenamentoPastas::lerChave(std::string_view userDirs, std::string_view chave, std::string_view home) {
    const std::string alvo = "XDG_" + std::string(chave) + "_DIR=";
    std::istringstream in{std::string(userDirs)};
    std::string linha;
    while (std::getline(in, linha)) {
      // comentário e linha de outra chave não contam
      if (linha.rfind(alvo, 0) != 0) {
        continue;
      }
      std::string v = linha.substr(alvo.size());
      if (v.size() >= 2 && v.front() == '"' && v.back() == '"') {
        v = v.substr(1, v.size() - 2);
      }
      constexpr std::string_view kHome = "$HOME";
      if (v.rfind(kHome, 0) == 0) {
        v = std::string(home) + v.substr(kHome.size());
      }
      // caminho relativo ou o próprio $HOME (o user-dirs usa isso para "desligar" a pasta) não serve
      if (v.empty() || v.front() != '/' || v == home || v == std::string(home) + "/") {
        return {};
      }
      return v;
    }
    return {};
  }

  PastasDaConta ArmazenamentoPastas::daConta(const std::string& home, const std::string& userDirs,
                                             const std::string& xdgData, const std::string& xdgCache) {
    std::string h = home;
    if (h.empty()) {
      const char* e = std::getenv("HOME");
      h = e != nullptr ? e : "";
    }
    std::string ud = userDirs;
    if (ud.empty() && !h.empty()) {
      const char* cfg = std::getenv("XDG_CONFIG_HOME");
      const std::string base = (cfg != nullptr && *cfg != '\0') ? cfg : h + "/.config";
      std::ifstream f(base + "/user-dirs.dirs");
      std::stringstream ss;
      ss << f.rdbuf();
      ud = ss.str();
    }
    auto env = [](const char* nome, const std::string& padrao) {
      const char* e = std::getenv(nome);
      return (e != nullptr && *e == '/') ? std::string(e) : padrao;
    };
    const std::string dados = !xdgData.empty() ? xdgData : env("XDG_DATA_HOME", h + "/.local/share");
    const std::string cache = !xdgCache.empty() ? xdgCache : env("XDG_CACHE_HOME", h + "/.cache");

    PastasDaConta p;
    p.downloads = lerChave(ud, "DOWNLOAD", h);
    if (p.downloads.empty()) p.downloads = h + "/Downloads";
    p.imagens = lerChave(ud, "PICTURES", h);
    if (p.imagens.empty()) p.imagens = h + "/Imagens";
    p.documentos = lerChave(ud, "DOCUMENTS", h);
    if (p.documentos.empty()) p.documentos = h + "/Documents";
    p.motor = dados + "/norvald";
    p.cache = cache;
    return p;
  }

} // namespace norvald
