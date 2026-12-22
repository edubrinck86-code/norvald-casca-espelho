#include "shell/norvald/prateleira_lista.h"

#include "net/uri.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace {

  fs::path arquivo() { return norvald::PrateleiraLista::pastaEstado() / "prateleira.json"; }

} // namespace

namespace norvald {

  fs::path PrateleiraLista::pastaEstado() {
    const char* estado = std::getenv("XDG_STATE_HOME");
    const char* casa = std::getenv("HOME");
    const fs::path base = (estado != nullptr && *estado != '\0')
                              ? fs::path(estado)
                              : fs::path(casa != nullptr ? casa : "/tmp") / ".local/state";
    return base / "noctalia";
  }

  std::pair<std::string, std::uint32_t> fichaDe(const fs::path& p) {
    std::string ext = p.extension().string();
    if (!ext.empty()) {
      ext.erase(0, 1);
    }
    std::ranges::transform(ext, ext.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    std::uint32_t cor = 0x9fc6c0;
    if (ext == "PDF") cor = 0xc0795c;
    else if (ext == "XLSX" || ext == "XLS" || ext == "ODS" || ext == "CSV") cor = 0xbdd394;
    else if (ext == "MD" || ext == "TXT" || ext == "DOCX" || ext == "DOC" || ext == "ODT") cor = 0xdca774;
    if (ext.size() > 4) {
      ext = ext.substr(0, 4);
    }
    return {ext.empty() ? std::string("ARQ") : ext, cor};
  }

  std::vector<std::string> caminhosDoTexto(const std::string& texto) {
    std::vector<std::string> out;
    std::size_t ini = 0;
    while (ini <= texto.size()) {
      auto fim = texto.find('\n', ini);
      if (fim == std::string::npos) {
        fim = texto.size();
      }
      std::string ln = texto.substr(ini, fim - ini);
      ini = fim + 1;
      while (!ln.empty() && (ln.back() == '\r' || ln.back() == ' ')) {
        ln.pop_back();
      }
      if (ln.starts_with("file://")) {
        ln = uri::normalizeFileUrl(ln);
      }
      std::error_code erro;
      if (!ln.empty() && ln.front() == '/' && fs::exists(ln, erro)) {
        out.push_back(ln);
      }
    }
    return out;
  }

  std::function<void(const std::string&)>& abrirNoArquivos() {
    static std::function<void(const std::string&)> f;
    return f;
  }

  std::vector<std::string> PrateleiraLista::ler() {
    std::vector<std::string> itens;
    std::ifstream in(arquivo());
    if (!in) {
      return itens;
    }
    const auto j = nlohmann::json::parse(in, nullptr, false);
    if (j.is_array()) {
      for (const auto& c : j) {
        if (c.is_string()) {
          itens.push_back(c.get<std::string>());
        }
      }
    }
    return itens;
  }

  void PrateleiraLista::gravar(const std::vector<std::string>& itens) {
    const fs::path destino = arquivo();
    std::error_code erro;
    fs::create_directories(destino.parent_path(), erro);
    // grava ao lado e troca: desligar no meio não deixa o arquivo pela metade
    const fs::path temp = destino.string() + ".novo";
    {
      std::ofstream out(temp, std::ios::trunc);
      out << nlohmann::json(itens).dump(2);
    }
    fs::rename(temp, destino, erro);
  }

  bool PrateleiraLista::guardar(const std::string& caminho) {
    auto itens = ler();
    if (std::ranges::find(itens, caminho) != itens.end()) {
      return false;
    }
    itens.push_back(caminho);
    gravar(itens);
    return true;
  }

} // namespace norvald
