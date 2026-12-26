#pragma once

// 26/12/2026: o que a Secretária está fazendo. O app escreve um arquivo na pasta da sessão e a casca só lê, avisada pelo
// inotify: sem app aberto e sem pergunta repetida. App que morreu no meio não deixa a ilha presa em "trabalhando".

#include <cstdint>
#include <functional>
#include <string>

class FileWatcher;

namespace norvald {

  enum class EstadoDela : std::uint8_t { Parada, Trabalhando, Espera, Terminou };

  struct FichaSecretaria {
    EstadoDela estado = EstadoDela::Parada;
    std::string titulo;  // o que foi pedido, ou o que ela espera
    std::string detalhe; // o passo de agora
    int pid = 0;
    bool operator==(const FichaSecretaria&) const = default;
    [[nodiscard]] bool chama() const noexcept { return estado == EstadoDela::Espera || estado == EstadoDela::Terminou; }
  };

  // texto que não dá para ler vale como parada
  FichaSecretaria lerFichaSecretaria(const std::string& json);

  class EstadoSecretaria {
  public:
    static EstadoSecretaria& instancia();
    void ligar(FileWatcher& vigia, std::function<void()> aoMudar);
    [[nodiscard]] FichaSecretaria atual() const;

  private:
    void reler();
    std::string m_caminho;
    FichaSecretaria m_ficha;
    std::function<void()> m_aoMudar;
  };

} // namespace norvald
