#pragma once

// 20/12/2026 (F9): lixeira no padrão freedesktop (Trash spec 1.0): <raiz>/files/<nome> + <raiz>/info/<nome>.trashinfo.
// Só a lixeira da pasta pessoal ($XDG_DATA_HOME/Trash). Arquivo em outro disco NÃO é copiado e apagado: a lixeira
// recusa com uma mensagem, porque copiar+apagar pode perder dado no meio do caminho.

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace norvald {

  class ArquivosLixeira {
  public:
    struct Entrada {
      std::string nome; // nome dentro de files/ (pode ter sufixo para não colidir)
      std::filesystem::path noLixo; // files/<nome>
      std::filesystem::path origem; // de onde veio
      std::string data;             // DeletionDate
      bool pasta = false;
      std::uintmax_t tamanho = 0;
    };
    struct Resultado {
      bool ok = false;
      std::string erro;
      std::string nome; // nome na lixeira (enviar) ou caminho restaurado (restaurar)
    };

    explicit ArquivosLixeira(std::filesystem::path raiz) : m_raiz(std::move(raiz)) {}

    [[nodiscard]] static std::filesystem::path padrao();

    [[nodiscard]] Resultado enviar(const std::filesystem::path& caminho) const;
    [[nodiscard]] std::vector<Entrada> listar() const;
    // volta ao lugar de origem; se já existe algo lá, restaura ao lado com " (restaurado)"
    [[nodiscard]] Resultado restaurar(const std::string& nome) const;
    // PERMANENTE: quem chama confirma com a pessoa antes
    [[nodiscard]] Resultado apagarDefinitivo(const std::string& nome) const;
    // PERMANENTE: quem chama confirma com a pessoa antes. Devolve quantos itens saíram.
    std::size_t esvaziar() const;

    [[nodiscard]] static std::string codificar(const std::string& caminho);
    [[nodiscard]] static std::string decodificar(const std::string& texto);
    [[nodiscard]] const std::filesystem::path& raiz() const noexcept { return m_raiz; }

  private:
    [[nodiscard]] static bool nomeValido(const std::string& nome);
    std::filesystem::path m_raiz;
  };

} // namespace norvald
