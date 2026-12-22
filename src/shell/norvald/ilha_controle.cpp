#include "shell/norvald/ilha_controle.h"

#include "shell/panel/panel_manager.h"

#include <algorithm>
#include <chrono>

namespace norvald {

  IlhaControle& IlhaControle::instancia() {
    static IlhaControle controle;
    return controle;
  }

  std::int64_t IlhaControle::agoraMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
  }

  void IlhaControle::pilulaEntrou(wl_output* saida) {
    m_saida = saida;
    m_maquina.pilulaEntrou(agoraMs());
    rearmar();
  }

  void IlhaControle::pilulaMoveu() {
    m_maquina.pilulaMoveu(agoraMs());
    rearmar(); // cada movimento empurra o prazo: um timer reprogramado, nada redesenhado
  }

  void IlhaControle::pilulaSaiu() {
    m_maquina.pilulaSaiu(agoraMs());
    rearmar();
  }

  void IlhaControle::painelEntrou() {
    m_maquina.painelEntrou(agoraMs());
    rearmar();
  }

  void IlhaControle::painelSaiu() {
    m_maquina.painelSaiu(agoraMs());
    rearmar();
  }

  void IlhaControle::painelEspiadoFechou() {
    m_maquina.espiadaFechadaDeFora();
    rearmar();
    avisarSeMudou();
  }

  void IlhaControle::meioAberto() {
    m_maquina.meioAberto();
    rearmar();
    avisarSeMudou();
  }

  void IlhaControle::meioFechado() {
    m_meioFechadoEm = agoraMs();
    m_maquina.meioFechado();
    rearmar();
    avisarSeMudou();
  }

  void IlhaControle::buscaAberta() {
    m_maquina.buscaAberta();
    rearmar();
    avisarSeMudou();
  }

  void IlhaControle::buscaFechada() {
    m_maquina.buscaFechada();
    rearmar();
    avisarSeMudou();
  }

  bool IlhaControle::meioFechouAgora() const { return agoraMs() - m_meioFechadoEm < 300; }

  void IlhaControle::rearmar() {
    // 22/12 (ele: "a espiada funciona quando quer"): a marca de "outro painel aberto" só era lida no disparo, e o
    // próprio painel da ilha contava como outro. Ao recolher, ela ficava presa em true; na entrada seguinte o prazo
    // vinha vazio, nenhum timer armava e a marca nunca era relida. Agora é relida sempre, sem contar a ilha.
    auto& pm = PanelManager::instance();
    m_maquina.outroPainelAberto(pm.isOpen() && pm.activePanelId() != "ilha");
    const auto prazo = m_maquina.prazo();
    if (!prazo.has_value()) {
      m_timer.stop();
      return;
    }
    const auto falta = std::max<std::int64_t>(1, *prazo - agoraMs());
    m_timer.start(std::chrono::milliseconds(falta), [this] { disparar(); });
  }

  void IlhaControle::disparar() {
    auto& pm = PanelManager::instance();
    m_maquina.outroPainelAberto(pm.isOpen() && pm.activePanelId() != "ilha");
    const IlhaAcao acao = m_maquina.avancar(agoraMs());
    if (acao == IlhaAcao::Espiar) {
      pm.openPanel("ilha", PanelOpenRequest{.output = m_saida});
    } else if (acao == IlhaAcao::Recolher) {
      pm.closePanelById("ilha");
    }
    rearmar();
    avisarSeMudou();
  }

  void IlhaControle::avisarSeMudou() {
    if (m_maquina.estado() == m_avisado) {
      return;
    }
    m_avisado = m_maquina.estado();
    for (const auto& ouvinte : m_ouvintes) {
      ouvinte(m_avisado);
    }
  }

} // namespace norvald
