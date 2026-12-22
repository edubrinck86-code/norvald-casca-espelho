#pragma once

// Norvald OS (21/12/2026, v4): o aro de todo vidro (fio de 1 px no topo) tem a cor do espaço atual, e o nome do
// espaço aparece um instante sob a ilha ao trocar. Esta classe só guarda o estado; não conhece Wayland nem tela.

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace norvald {

  inline constexpr std::uint32_t kCobreEspaco = 0xc8834f; // espaço sem cor própria

  // cor do protótipo v4 pelo nome do espaço (sem diferenciar caixa); desconhecido ou vazio = cobre
  [[nodiscard]] std::uint32_t corPadraoDoEspaco(std::string_view nome);

  class AroEspaco {
  public:
    using Ouvinte = std::function<void(const std::string& nome, std::uint32_t cor)>;

    static AroEspaco& instancia();

    // 1ª chamada só registra (início da casca não é "troca"). Depois, devolve true se a área mudou e avisa os ouvintes.
    bool trocar(const std::string& area, const std::string& nome);
    // cor escolhida pela pessoa para um nome; hex 0 desfaz e volta à padrão
    void definirCor(const std::string& nome, std::uint32_t hex);

    [[nodiscard]] std::uint32_t corAtual() const { return m_cor; }
    // sem cor escolhida nem cor de fábrica: quem desenha usa a cor do tema (22/12: o cobre fixo destoava do lilás)
    [[nodiscard]] bool semCorPropria() const;
    [[nodiscard]] const std::string& nomeAtual() const { return m_nome; }
    [[nodiscard]] std::uint32_t corDe(const std::string& nome) const;

    void aoTrocar(Ouvinte ouvinte) { m_ouvintes.push_back(std::move(ouvinte)); }

  private:
    std::string m_area;
    std::string m_nome;
    std::uint32_t m_cor = kCobreEspaco;
    bool m_iniciado = false;
    std::unordered_map<std::string, std::uint32_t> m_personalizadas;
    std::vector<Ouvinte> m_ouvintes;
  };

} // namespace norvald
