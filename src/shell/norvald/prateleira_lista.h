#pragma once

// Norvald OS (14/12/2026): a lista da prateleira rápida, num lugar só. A prateleira mostra; o Arquivos e a própria
// prateleira guardam. Fica em ~/.local/state/noctalia/prateleira.json (caminhos dos arquivos), lida a cada uso.

#include <cstdint>
#include <functional>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace norvald {

  // .ficha do protótipo: a extensão (até 4 letras) e a cor do quadro (pdf cobre, planilha verde, texto âmbar)
  std::pair<std::string, std::uint32_t> fichaDe(const std::filesystem::path& arquivo);

  // "file:///a%20b\n/c/d": o texto de um text/uri-list (ou caminhos soltos, um por linha). Só devolve o que existe.
  std::vector<std::string> caminhosDoTexto(const std::string& texto);

  // a casca liga isto ao Arquivos (Application); a prateleira usa para "Mostrar no Arquivos"
  std::function<void(const std::string&)>& abrirNoArquivos();

  class PrateleiraLista {
  public:
    static std::vector<std::string> ler();
    static void gravar(const std::vector<std::string>& itens);
    // devolve false se já estava lá
    static bool guardar(const std::string& caminho);
    // 21/12: ~/.local/state/noctalia (ou $XDG_STATE_HOME/noctalia); a lista e a fila de pedidos moram aqui
    static std::filesystem::path pastaEstado();
  };

} // namespace norvald
