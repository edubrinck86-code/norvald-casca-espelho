#pragma once

// Norvald: quando a espiada abre e quando se recolhe. Esta classe não sabe de Wayland, painéis nem timers: recebe eventos
// com a hora em ms e diz o que fazer; quem a usa arma UM timer para o `prazo()`. Parada, não gasta nada.

#include <cstdint>
#include <optional>

namespace norvald::espiada {

  enum class Acao : std::uint8_t { Nenhuma, Espiar, Recolher };

  struct Tempos {
    std::int64_t intencaoMs = 250; // mouse parado na hora antes de espiar
    std::int64_t folgaMs = 300;    // fora da pílula e do painel por tanto tempo antes de recolher
  };

  class Maquina {
  public:
    explicit Maquina(Tempos tempos = {}) : m_tempos(tempos) {}

    [[nodiscard]] bool espiando() const noexcept { return m_espiando; }

    // ponteiro na hora da barra
    void pilulaEntrou(std::int64_t t);
    void pilulaMoveu(std::int64_t t);
    void pilulaSaiu(std::int64_t t);
    // ponteiro em qualquer área do painel; trocar entre elas é saiu + entrou no mesmo instante e não conta como sair
    void painelEntrou();
    void painelSaiu(std::int64_t t);

    // com outro painel aberto a ilha não espia por cima dele
    void outroPainelAberto(bool aberto) noexcept { m_outroPainel = aberto; }
    // o painel fechou por conta própria (outro abriu, clique); só espia de novo depois de um movimento novo
    void fechadaDeFora() noexcept;

    // instante em que `avancar` passa a agir; vazio = nada a esperar
    [[nodiscard]] std::optional<std::int64_t> prazo() const noexcept;
    Acao avancar(std::int64_t t) noexcept;

  private:
    Tempos m_tempos;
    bool m_espiando = false;
    bool m_pilulaDentro = false;
    bool m_painelDentro = false;
    bool m_outroPainel = false;
    std::optional<std::int64_t> m_ultimoMovimento; // só vale recolhida, com o ponteiro dentro
    std::optional<std::int64_t> m_foraDesde;       // só vale espiando, com o ponteiro fora de tudo
  };

} // namespace norvald::espiada
