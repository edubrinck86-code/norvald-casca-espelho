#include "shell/norvald/armazenamento_limpeza.h"

#include "shell/norvald/armazenamento_medidor.h"

#include <algorithm>
#include <filesystem>

namespace norvald {

  namespace fs = std::filesystem;

  std::vector<std::string> ArmazenamentoLimpeza::apagaveisPadrao() {
    return {"google-chrome", "chromium", "mozilla", "thumbnails", "gnome-desktop-thumbnailer", "mesa_shader_cache*",
            "qtshadercache*", "fontconfig", "gstreamer-1.0", "matplotlib", "pip", "event-sound-cache*",
            "Sandbox Interactive GmbH"};
  }

  bool ArmazenamentoLimpeza::pastaSegura(const std::string& pasta, const std::string& home) {
    if (pasta.empty() || pasta.front() != '/') {
      return false;
    }
    const fs::path p = fs::path(pasta).lexically_normal();
    // lexically_normal deixa "/" no fim de "a/b/"; tira para comparar e contar
    std::string txt = p.string();
    while (txt.size() > 1 && txt.back() == '/') txt.pop_back();
    if (!home.empty()) {
      std::string h = fs::path(home).lexically_normal().string();
      while (h.size() > 1 && h.back() == '/') h.pop_back();
      if (txt == h) {
        return false;
      }
    }
    int niveis = 0;
    for (const auto& parte : fs::path(txt)) {
      if (!parte.empty() && parte != "/") ++niveis;
    }
    return niveis >= 3 && txt.find("..") == std::string::npos;
  }

  namespace {

    bool podeApagar(const std::string& nome, const std::vector<std::string>& apagaveis) {
      return std::any_of(apagaveis.begin(), apagaveis.end(), [&](const std::string& a) {
        return !a.empty() && a.back() == '*' ? nome.rfind(a.substr(0, a.size() - 1), 0) == 0 : nome == a;
      });
    }

    // os itens de primeiro nível que a limpeza apagaria; vazio se a pasta não é segura
    std::vector<fs::path> selecionar(const std::string& pasta, const std::string& home,
                                     const std::vector<std::string>& apagaveis) {
      std::vector<fs::path> out;
      if (!ArmazenamentoLimpeza::pastaSegura(pasta, home)) {
        return out;
      }
      std::error_code ec;
      if (!fs::is_directory(pasta, ec)) {
        return out;
      }
      for (fs::directory_iterator it(pasta, fs::directory_options::skip_permission_denied, ec), fim; !ec && it != fim;
           it.increment(ec)) {
        if (podeApagar(it->path().filename().string(), apagaveis)) {
          out.push_back(it->path());
        }
      }
      return out;
    }

  } // namespace

  std::uint64_t ArmazenamentoLimpeza::medirApagavel(const std::string& pasta, const std::string& home,
                                                    const std::vector<std::string>& apagaveis) {
    std::uint64_t total = 0;
    for (const auto& item : selecionar(pasta, home, apagaveis)) {
      total += ArmazenamentoMedidor::tamanho(item.string());
    }
    return total;
  }

  std::uint64_t ArmazenamentoLimpeza::limpar(const std::string& pasta, const std::string& home,
                                             const std::vector<std::string>& apagaveis) {
    std::uint64_t liberado = 0;
    for (const auto& item : selecionar(pasta, home, apagaveis)) {
      const std::uint64_t t = ArmazenamentoMedidor::tamanho(item.string());
      std::error_code er;
      fs::remove_all(item, er); // remove_all não segue link simbólico
      if (!er) {
        liberado += t;
      }
    }
    return liberado;
  }

} // namespace norvald
