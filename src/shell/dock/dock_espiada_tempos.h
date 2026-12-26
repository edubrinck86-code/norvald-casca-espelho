#pragma once

#include <cstdint>
#include <optional>

namespace shell::dock {

  // Relógio da espiada do ícone do dock (v4, 21/12/2026), sem Wayland nem timer: quem usa passa o "agora" em ms
  // e pergunta o que fazer. Assim a regra "para em cima espia" fica testável.
  //   - mouse parado 650 ms sobre um app abre a espiada daquele app;
  //   - sair do ícone ou do painel fecha com folga de 260 ms (dá tempo de cruzar o vão até o painel);
  //   - clicar no dock fecha na hora e cancela o que estava pendente.
  class EspiadaTempos {
  public:
    static constexpr std::int64_t kIntencaoMs = 650; // 22/12 (ele: "aumentar um pouco o ms"); era 450
    static constexpr std::int64_t kFolgaMs = 260;

    enum class AcaoTipo : std::uint8_t { Nada, Abrir, Fechar };
    struct Acao {
      AcaoTipo tipo = AcaoTipo::Nada;
      int item = -1; // índice do item, só em Abrir
    };

    void ponteiroEntrouNoItem(int item, std::int64_t agoraMs);
    // Qualquer movimento sobre o ícone recomeça os 650 ms: "parado" é o que conta.
    void ponteiroMoveuNoItem(std::int64_t agoraMs);
    // App sem janela não tem espiada: se a de outro app está aberta, fecha já (24/12: o nome dele não aparecia).
    // Chamar antes de ponteiroEntrouNoItem; true se quem usa deve derrubar o painel.
    [[nodiscard]] bool cedeParaItemSemJanela(int item);
    void ponteiroSaiuDoItem(std::int64_t agoraMs);
    void ponteiroEntrouNoPainel();
    void ponteiroSaiuDoPainel(std::int64_t agoraMs);
    void clicou();
    // Chamar quando o timer disparar (ou a cada tick). Devolve no máximo uma ação.
    Acao avancar(std::int64_t agoraMs);

    // Próximo instante em que avancar() pode ter algo a fazer; nullopt se nada pendente.
    [[nodiscard]] std::optional<std::int64_t> proximoPrazoMs() const;
    [[nodiscard]] bool aberta() const noexcept { return m_itemAberto >= 0; }
    [[nodiscard]] int itemAberto() const noexcept { return m_itemAberto; }

  private:
    int m_itemAberto = -1;
    int m_itemSobre = -1; // item sob o mouse agora (-1 = nenhum)
    bool m_noPainel = false;
    std::optional<std::int64_t> m_prazoAbrir;
    std::optional<std::int64_t> m_prazoFechar;
  };

} // namespace shell::dock
