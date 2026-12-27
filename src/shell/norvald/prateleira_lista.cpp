#include "shell/norvald/prateleira_lista.h"

#include "net/uri.h"
#include "util/file_utils.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>

namespace fs = std::filesystem;

namespace norvald {

  namespace {
    fs::path casa() {
      const char* h = std::getenv("HOME");
      return h != nullptr && *h != '\0' ? fs::path(h) : fs::path("/tmp");
    }

    // a mesma pasta de estado do resto da casca
    fs::path arquivo() { return fs::path(FileUtils::stateDir()) / "prateleira.json"; }
  } // namespace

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
    const fs::path novo = destino.string() + ".novo";
    {
      std::ofstream out(novo, std::ios::trunc);
      out << nlohmann::json(itens).dump(2);
    }
    fs::rename(novo, destino, erro);
  }

  bool PrateleiraLista::guardar(const std::string& caminho) {
    auto itens = ler();
    if (std::ranges::contains(itens, caminho)) {
      return false;
    }
    itens.push_back(caminho);
    gravar(itens);
    return true;
  }

  void PrateleiraLista::tirar(const std::string& caminho) {
    auto itens = ler();
    if (std::erase(itens, caminho) > 0) {
      gravar(itens);
    }
  }

  fs::path pastaDaConta(std::string_view chave, std::string_view reserva) {
    // direto na pasta pessoal: a casca roda com XDG_CONFIG_HOME próprio, onde este arquivo não existe
    std::ifstream in(casa() / ".config/user-dirs.dirs");
    for (std::string linha; std::getline(in, linha);) {
      if (!linha.starts_with(chave) || linha.size() <= chave.size() + 2 || linha[chave.size()] != '=') {
        continue;
      }
      const auto ini = linha.find('"');
      const auto fim = linha.rfind('"');
      if (ini == std::string::npos || fim <= ini) {
        continue;
      }
      const std::string valor = linha.substr(ini + 1, fim - ini - 1);
      if (valor.starts_with("$HOME/")) {
        return casa() / valor.substr(6);
      }
      if (valor.starts_with('/')) {
        return valor;
      }
    }
    return casa() / reserva;
  }

  std::string tipoDoArquivo(const fs::path& p) {
    std::string ext = p.extension().string();
    if (ext.size() < 2) {
      return "ARQ";
    }
    ext = ext.substr(1, 4);
    std::ranges::transform(ext, ext.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return ext;
  }

  std::string enderecoDoArquivo(const fs::path& arquivo) {
    std::string e = "file://";
    for (const auto& parte : arquivo.relative_path()) {
      e += "/" + uri::encodeComponent(parte.string());
    }
    return e;
  }

} // namespace norvald
