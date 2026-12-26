#include "shell/norvald/notas_recentes.h"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <system_error>
#include <utility>

namespace fs = std::filesystem;

namespace norvald {

  namespace {
    constexpr std::size_t kLeituraMax = 4096; // só o começo: basta para a primeira linha

    std::string variavel(const char* nome) {
      const char* v = std::getenv(nome);
      return v != nullptr ? v : "";
    }

    // XDG_DOCUMENTS_DIR="$HOME/Documentos" em user-dirs.dirs
    fs::path pastaDeDocumentos() {
      const std::string casa = variavel("HOME");
      std::string config = variavel("XDG_CONFIG_HOME");
      if (config.empty()) {
        config = casa + "/.config";
      }
      std::ifstream f(fs::path(config) / "user-dirs.dirs");
      constexpr std::string_view chave = "XDG_DOCUMENTS_DIR=\"";
      for (std::string l; std::getline(f, l);) {
        if (!l.starts_with(chave) || !l.ends_with('"')) {
          continue;
        }
        std::string valor = l.substr(chave.size(), l.size() - chave.size() - 1);
        if (valor.starts_with("$HOME")) {
          valor.replace(0, 5, casa);
        }
        return valor;
      }
      return fs::path(casa) / "Documentos";
    }

    std::string_view aparar(std::string_view t) {
      const auto a = t.find_first_not_of(" \t\r");
      return a == std::string_view::npos ? std::string_view{} : t.substr(a, t.find_last_not_of(" \t\r") - a + 1);
    }

    // tira a marca do começo da linha (título, lista, caixa, citação) e a ênfase
    std::string semMarcas(std::string_view linha) {
      linha = aparar(linha);
      while (!linha.empty() && (linha.front() == '#' || linha.front() == '>')) {
        linha = aparar(linha.substr(1));
      }
      if (linha.starts_with("- ") || linha.starts_with("* ") || linha.starts_with("+ ")) {
        linha = aparar(linha.substr(2));
      }
      if (linha.starts_with("[ ] ") || linha.starts_with("[x] ") || linha.starts_with("[X] ")) {
        linha = aparar(linha.substr(4));
      }
      std::string saida(linha);
      for (const std::string_view marca : {"**", "==", "`"}) {
        for (auto p = saida.find(marca); p != std::string::npos; p = saida.find(marca, p)) {
          saida.erase(p, marca.size());
        }
      }
      return saida;
    }
  } // namespace

  fs::path pastaDasNotas() {
    const std::string propria = variavel("NORVALD_NOTAS");
    return propria.empty() ? pastaDeDocumentos() / "Notas" : fs::path(propria);
  }

  std::string primeiraLinhaDaNota(std::string_view md, std::string_view titulo) {
    bool cabecalho = md.starts_with("---\n");
    bool primeira = true;
    while (!md.empty()) {
      const auto fim = md.find('\n');
      const std::string_view linha = aparar(md.substr(0, fim));
      md = fim == std::string_view::npos ? std::string_view{} : md.substr(fim + 1);
      if (cabecalho) {
        cabecalho = primeira || linha != "---";
        primeira = false;
        continue;
      }
      if (linha.empty() || linha.starts_with("---") || linha.starts_with("```") || linha.starts_with("|")) {
        continue;
      }
      if (std::string limpa = semMarcas(linha); !limpa.empty() && limpa != titulo) {
        return limpa;
      }
    }
    return {};
  }

  std::vector<NotaRecente> notasRecentes(const fs::path& pasta, std::size_t quantas) {
    std::vector<std::pair<fs::file_time_type, fs::path>> achadas;
    std::error_code erro;
    for (fs::directory_iterator it(pasta, erro), fim; !erro && it != fim; it.increment(erro)) {
      std::error_code e;
      const auto& p = it->path();
      if (p.extension() != ".md" || p.filename().string().starts_with(".") || !it->is_regular_file(e) || e) {
        continue;
      }
      const auto quando = it->last_write_time(e);
      if (!e) {
        achadas.emplace_back(quando, p);
      }
    }
    std::ranges::sort(achadas, [](const auto& a, const auto& b) {
      return a.first != b.first ? a.first > b.first : a.second < b.second;
    });
    std::vector<NotaRecente> saida;
    for (const auto& [_, p] : achadas) {
      if (saida.size() >= quantas) {
        break;
      }
      std::string texto(kLeituraMax, '\0');
      std::ifstream f(p, std::ios::binary);
      f.read(texto.data(), static_cast<std::streamsize>(texto.size()));
      texto.resize(static_cast<std::size_t>(std::max<std::streamsize>(0, f.gcount())));
      const std::string titulo = p.stem().string();
      saida.push_back({titulo, primeiraLinhaDaNota(texto, titulo)});
    }
    return saida;
  }

} // namespace norvald
