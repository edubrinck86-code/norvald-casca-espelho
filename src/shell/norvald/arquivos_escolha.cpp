#include "shell/norvald/arquivos_escolha.h"

#include "net/uri.h"

#include <algorithm>
#include <fnmatch.h>
#include <gio/gio.h>

namespace norvald {

  bool FiltroEscolha::aceita(const std::filesystem::path& arquivo) const {
    if (globs.empty() && mimes.empty()) return true;
    const std::string nomeArq = arquivo.filename().string();
    if (std::ranges::any_of(globs, [&](const std::string& g) {
          return fnmatch(g.c_str(), nomeArq.c_str(), FNM_CASEFOLD) == 0;
        })) {
      return true;
    }
    if (mimes.empty()) return false;
    // só pelo nome: abrir cada arquivo da pasta para olhar o conteúdo travaria a janela
    char* tipo = g_content_type_guess(nomeArq.c_str(), nullptr, 0, nullptr);
    const bool serve = tipo != nullptr && std::ranges::any_of(mimes, [&](const std::string& m) {
      if (m == "*/*" || m == "application/octet-stream") return true;
      if (m.ends_with("/*")) return std::string_view(tipo).starts_with(std::string_view(m).substr(0, m.size() - 1));
      return static_cast<bool>(g_content_type_is_a(tipo, m.c_str()));
    });
    g_free(tipo);
    return serve;
  }

  std::string PedidoEscolha::verbo() const {
    if (!botao.empty()) {
      // rótulo do GTK: "_Adicionar" marca a letra do atalho; "__" é um sublinhado de verdade
      std::string r;
      for (std::size_t i = 0; i < botao.size(); ++i) {
        if (botao[i] == '_' && (i + 1 >= botao.size() || botao[++i] != '_')) {
          if (i < botao.size()) r.push_back(botao[i]);
          continue;
        }
        r.push_back(botao[i]);
      }
      return r;
    }
    if (tipo == Tipo::Salvar || tipo == Tipo::SalvarVarios) return "Salvar";
    return tipo == Tipo::Pasta ? "Escolher" : "Abrir";
  }

  std::string uriDoArquivo(const std::filesystem::path& caminho) {
    std::string r = "file://";
    for (const auto& pedaco : caminho.lexically_normal().relative_path()) {
      if (pedaco.empty()) continue; // barra no fim
      r += "/" + uri::encodeComponent(pedaco.string());
    }
    return r == "file://" ? "file:///" : r;
  }

} // namespace norvald
