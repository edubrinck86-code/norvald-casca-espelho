#include "shell/norvald/espiada_controle.h"

#include "render/scene/input_area.h"
#include "shell/panel/panel_manager.h"

#include <algorithm>
#include <chrono>

namespace norvald::espiada {

  Controle& Controle::instancia() {
    static Controle controle;
    return controle;
  }

  std::int64_t Controle::agoraMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
  }

  void Controle::escutar(InputArea& area, wl_output* saida) {
    area.setOnEnter([this, saida](const InputArea::PointerData&) {
      m_saida = saida;
      m_maquina.pilulaEntrou(agoraMs());
      rearmar();
    });
    area.setOnMotion([this](const InputArea::PointerData&) {
      m_maquina.pilulaMoveu(agoraMs());
      rearmar(); // cada movimento empurra o prazo: um timer reprogramado, nada redesenhado
    });
    area.setOnLeave([this] {
      m_maquina.pilulaSaiu(agoraMs());
      rearmar();
    });
  }

  void Controle::painelEntrou() {
    m_maquina.painelEntrou();
    rearmar();
  }

  void Controle::painelSaiu() {
    m_maquina.painelSaiu(agoraMs());
    rearmar();
  }

  void Controle::painelFechou() {
    m_maquina.fechadaDeFora();
    rearmar();
  }

  void Controle::rearmar() {
    // 22/12 (ele: "a espiada funciona quando quer"): a marca de outro painel é relida sempre, sem contar a própria espiada
    auto& pm = PanelManager::instance();
    m_maquina.outroPainelAberto(pm.isOpen() && pm.activePanelId() != kPainel);
    const auto prazo = m_maquina.prazo();
    if (!prazo.has_value()) {
      m_timer.stop();
      return;
    }
    const auto falta = std::max<std::int64_t>(1, *prazo - agoraMs());
    m_timer.start(std::chrono::milliseconds(falta), [this] { disparar(); });
  }

  void Controle::disparar() {
    auto& pm = PanelManager::instance();
    m_maquina.outroPainelAberto(pm.isOpen() && pm.activePanelId() != kPainel);
    const Acao acao = m_maquina.avancar(agoraMs());
    if (acao == Acao::Espiar) {
      pm.openPanel(kPainel, PanelOpenRequest{.output = m_saida});
    } else if (acao == Acao::Recolher) {
      pm.closePanelById(kPainel);
    }
    rearmar();
  }

} // namespace norvald::espiada
