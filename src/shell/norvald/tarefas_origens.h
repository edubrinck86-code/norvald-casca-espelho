#pragma once

// A origem de uma tarefa (um link norvald:// do contrato v1 do motor), guardada só neste computador, por id da
// tarefa. O Google nunca recebe o link. A casca não resolve o link: guarda como veio e entrega ao sistema.

#include <filesystem>
#include <map>
#include <string>
#include <string_view>

namespace norvald::tarefas {

  [[nodiscard]] bool ehOrigem(std::string_view link);

  class Origens {
  public:
    // caminho vazio = só em memória (demonstração)
    void abrir(std::filesystem::path arquivo);
    [[nodiscard]] std::string de(const std::string& id) const;
    // link vazio tira; o que não é norvald:// é recusado
    void definir(const std::string& id, const std::string& link);
    // o Google deu outro id à mesma tarefa (mudança de lista)
    void trocarId(const std::string& antigo, const std::string& novo);

  private:
    void salvar() const;

    std::filesystem::path m_arquivo;
    std::map<std::string, std::string> m_links;
  };

} // namespace norvald::tarefas
