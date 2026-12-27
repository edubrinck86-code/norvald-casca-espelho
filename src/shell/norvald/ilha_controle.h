#pragma once

// 21/12/2026 (v4, U2): liga a máquina da ilha ao resto da casca. É o único dono do estado: o relógio da barra
// (ClockWidget), o painel espiado, o painel do meio e o lançador só contam o que aconteceu; este objeto arma o timer
// único do `prazo()` e abre ou fecha o painel "ilha". Parada, a ilha não tem timer ligado.

#include "core/timer_manager.h"
#include "shell/norvald/ilha_maquina.h"

#include <functional>
#include <vector>

struct wl_output;

namespace norvald {

  class IlhaControle {
  public:
    static IlhaControle& instancia();

    // ClockWidget (a pílula)
    void pilulaEntrou(wl_output* saida);
    void pilulaMoveu();
    void pilulaSaiu();
    // painel espiado
    void painelEntrou();
    void painelSaiu();
    void painelEspiadoFechou();
    // meio e lançador
    void meioAberto();
    void meioFechado();
    // 22/12 (ele: "o segundo clique no clima não fecha, reabre"): o clique fora fecha o meio antes de o clique
    // chegar à pílula; quem abre o meio pela pílula pergunta se ele acabou de fechar e, se sim, não reabre.
    [[nodiscard]] bool meioFechouAgora() const;
    void buscaAberta();
    void buscaFechada();

    [[nodiscard]] IlhaEstado estado() const noexcept { return m_maquina.estado(); }
    [[nodiscard]] bool espiando() const noexcept { return m_maquina.estado() == IlhaEstado::Espiada; }
    [[nodiscard]] wl_output* saida() const noexcept { return m_saida; }

    // Quem precisa saber das mudanças (os avisos/toasts saem da frente com a ilha espiada ou aberta).
    // Os ouvintes vivem até o fim do processo, como o controle.
    using Ouvinte = std::function<void(IlhaEstado)>;
    void ouvir(Ouvinte ouvinte) { m_ouvintes.push_back(std::move(ouvinte)); }

  private:
    IlhaControle() = default;
    [[nodiscard]] static std::int64_t agoraMs();
    void rearmar();
    void disparar();
    void avisarSeMudou();

    IlhaMaquina m_maquina{IlhaTempos{}};
    Timer m_timer;
    wl_output* m_saida = nullptr;
    IlhaEstado m_avisado = IlhaEstado::Compacta;
    std::int64_t m_meioFechadoEm = 0;
    std::vector<Ouvinte> m_ouvintes;
  };

} // namespace norvald
