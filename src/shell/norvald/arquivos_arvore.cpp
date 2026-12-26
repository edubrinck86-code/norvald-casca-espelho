#include "shell/norvald/arquivos_arvore.h"

#include <algorithm>
#include <cctype>
#include <string>
#include <system_error>

namespace fs = std::filesystem;

namespace norvald {

  namespace {

    bool oculto(const fs::path& p) {
      const auto nome = p.filename().string();
      return !nome.empty() && nome.front() == '.';
    }

    std::string chave(const fs::path& p) {
      std::string s = p.filename().string();
      std::ranges::transform(s, s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
      return s;
    }

    // sem a barra do fim e sem "." / "..": "/a/b/" e "/a/./b" comparam igual a "/a/b"
    fs::path limpo(const fs::path& p) {
      fs::path r = p.lexically_normal();
      if (r.has_relative_path() && r.filename().empty()) r = r.parent_path();
      return r;
    }

  } // namespace

  std::vector<fs::path> ArquivosArvore::subpastas(const fs::path& pasta, bool ocultas, std::size_t teto) {
    std::vector<fs::path> r;
    std::error_code ec;
    for (fs::directory_iterator it(pasta, fs::directory_options::skip_permission_denied, ec), fim; !ec && it != fim;
         it.increment(ec)) {
      if (!ocultas && oculto(it->path())) continue;
      std::error_code e2;
      if (it->is_directory(e2)) r.push_back(it->path());
    }
    std::ranges::sort(r, [](const fs::path& a, const fs::path& b) { return chave(a) < chave(b); });
    if (r.size() > teto) r.resize(teto);
    return r;
  }

  bool ArquivosArvore::temSubpastas(const fs::path& pasta, bool ocultas) {
    std::error_code ec;
    for (fs::directory_iterator it(pasta, fs::directory_options::skip_permission_denied, ec), fim; !ec && it != fim;
         it.increment(ec)) {
      if (!ocultas && oculto(it->path())) continue;
      std::error_code e2;
      if (it->is_directory(e2)) return true;
    }
    return false;
  }

  std::vector<fs::path> ArquivosArvore::caminhoAte(const fs::path& raiz, const fs::path& alvo) {
    const fs::path r = limpo(raiz);
    const fs::path a = limpo(alvo);
    const fs::path rel = a.lexically_relative(r);
    if (rel.empty() || rel == "." || *rel.begin() == "..") return {};
    std::vector<fs::path> saida{r};
    fs::path atual = r;
    auto fim = rel.end();
    --fim; // o último componente é o próprio alvo, que não precisa se abrir
    for (auto it = rel.begin(); it != fim; ++it) {
      atual /= *it;
      saida.push_back(atual);
    }
    return saida;
  }

} // namespace norvald
