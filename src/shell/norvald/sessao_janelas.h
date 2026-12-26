#pragma once

// Norvald OS (22/12/2026): guarda quais apps estão abertos e onde, e os reabre na próxima entrada. A decisão pura está em
// sessao_janelas_logica.h. Reabre uma vez por sessão do Wayfire: atualizar a casca no meio do dia não abre nada.

#include "core/timer_manager.h"
#include "shell/norvald/sessao_janelas_logica.h"

#include <chrono>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace norvald {

  class SessaoJanelas {
  public:
    using Abrir = std::function<void(const std::string& app)>;

    static std::string caminhoEscolha(); // ~/.config/norvald/sessao.json
    static std::string caminhoRetrato(); // ~/.local/state/noctalia/sessao-janelas.json
    static bool lerAtiva(const std::string& arquivo = caminhoEscolha()); // sem arquivo = ligada (pedido dele)
    static bool gravarAtiva(bool ativa, const std::string& arquivo = caminhoEscolha());

    explicit SessaoJanelas(Abrir abrir);
    void iniciar();
    // antes de sair, reiniciar ou desligar: guarda agora e para de olhar, senão o retrato pegaria os apps fechando
    void despedir();

  private:
    struct EmLugar {
      sessao::Janela guardada;
      std::uint64_t id = 0;
      int espera = 0; // passos até a posição final (o encaixe tem animação)
    };

    void passo();
    void reabrir(const std::vector<sessao::Janela>& agora, const std::vector<sessao::Saida>& saidas);
    void porNoLugar(const sessao::Janela& nova, const std::vector<sessao::Saida>& saidas, sessao::Janela guardada);
    void vigiar(std::vector<sessao::Janela> agora);
    void gravar(const std::vector<sessao::Janela>& janelas);

    Abrir m_abrir;
    Timer m_timer;
    bool m_reabrindo = false;
    std::vector<sessao::Janela> m_faltam;
    std::vector<std::string> m_abrirDepois;
    std::vector<EmLugar> m_emLugar;
    std::set<std::uint64_t> m_vistas;
    std::vector<sessao::Janela> m_gravado;
    std::optional<std::size_t> m_encolheuPara; // menos janelas que o gravado, à espera de confirmação
    std::chrono::steady_clock::time_point m_inicio;
    std::chrono::steady_clock::time_point m_proximaAbertura;
    std::chrono::steady_clock::time_point m_paradoAte;
  };

  // 22/12/2026: desmaximizar e maximizar de novo puxava a janela para o workspace à vista a cada atualização da casca
  void reajustarMaximizadas();

} // namespace norvald
