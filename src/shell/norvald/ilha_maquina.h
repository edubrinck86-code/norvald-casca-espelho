#pragma once

// 21/12/2026 (v4, U2): os quatro estados da ilha (a pílula da hora) e o que faz um passar para o outro.
// "Para em cima espia; clica cresce; tudo nasce da peça tocada." Esta classe não sabe de Wayland, painéis nem timers:
// recebe eventos com a hora em ms e diz quando espiar ou recolher; quem a usa arma UM timer para o `prazo()`.
// Assim o teste roda sem casca e, parada, a ilha não gasta nada (régua dele: casca parada < 1% de CPU).

#include <cstdint>
#include <optional>

namespace norvald {

  enum class IlhaEstado : std::uint8_t {
    Compacta, // hora · data · clima
    Espiada,  // mouse parado: a ilha se alarga com Próximo, Tocando e Avisos
    Aberta,   // clique: o painel do meio (avisos, tarefas, agenda)
    Busca,    // Alt+Espaço / Cmd+Espaço: o lançador
  };

  enum class IlhaAcao : std::uint8_t { Nenhuma, Espiar, Recolher };

  struct IlhaTempos {
    std::int64_t intencaoMs = 250; // mouse parado na pílula antes de espiar (e::msIntencaoIlha)
    std::int64_t folgaMs = 300;    // fora da pílula e do painel por tanto tempo antes de recolher
  };

  class IlhaMaquina {
  public:
    explicit IlhaMaquina(IlhaTempos tempos = {}) : m_tempos(tempos) {}

    [[nodiscard]] IlhaEstado estado() const noexcept { return m_estado; }

    // ponteiro na pílula (o relógio da barra)
    void pilulaEntrou(std::int64_t t);
    void pilulaMoveu(std::int64_t t);
    void pilulaSaiu(std::int64_t t);
    // ponteiro em qualquer área do painel espiado (cada cartão e o fundo avisam; a troca entre elas é saiu+entrou
    // no mesmo instante e não conta como sair)
    void painelEntrou(std::int64_t t);
    void painelSaiu(std::int64_t t);

    // outro painel (Central, Rápido…) aberto: a ilha não espia por cima dele
    void outroPainelAberto(bool aberto) noexcept { m_outroPainel = aberto; }

    void meioAberto() noexcept;
    void meioFechado() noexcept;
    void buscaAberta() noexcept;
    void buscaFechada() noexcept;
    // o PanelManager fechou o painel espiado por conta própria (outro painel abriu, Esc…)
    void espiadaFechadaDeFora() noexcept;

    // Instante (ms) em que `avancar` passa a agir; vazio = nada a esperar, nenhum timer.
    [[nodiscard]] std::optional<std::int64_t> prazo() const noexcept;
    // Aplica o que venceu até `t`. Espiar/Recolher já mudaram o estado; quem chama abre/fecha o painel.
    IlhaAcao avancar(std::int64_t t) noexcept;

  private:
    void zerarIntencao() noexcept;

    IlhaTempos m_tempos;
    IlhaEstado m_estado = IlhaEstado::Compacta;
    bool m_pilulaDentro = false;
    bool m_painelDentro = false;
    bool m_outroPainel = false;
    std::optional<std::int64_t> m_ultimoMovimento; // só vale na Compacta, com o ponteiro dentro
    std::optional<std::int64_t> m_foraDesde;       // só vale na Espiada, com o ponteiro fora de tudo
  };

} // namespace norvald
