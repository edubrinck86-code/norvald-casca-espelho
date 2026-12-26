#include "shell/norvald/relogios_fuso.h"

#include "core/timer_manager.h"
#include "shell/norvald/fuso_logica.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/relevo.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"

#include <array>
#include <chrono>

namespace e = norvald::estilo;

namespace {

  class RelogiosFuso : public Flex {
  public:
    explicit RelogiosFuso(float s) {
      setAlign(FlexAlign::Stretch);
      setGap(e::rGrupo * s);
      for (std::size_t i = 0; i < norvald::kCidadesPadrao.size(); ++i) {
        Relogio& r = m_relogios[i];
        auto peca = ui::column(
            {.align = FlexAlign::Stretch, .gap = 0.0F, .paddingV = e::rGrupo * s, .paddingH = e::e3 * s, .flexGrow = 1.0F},
            ui::row({.align = FlexAlign::Center, .gap = e::rColado * s},
                    ui::glyph({.out = &r.ceu, .glyph = "sun", .glyphSize = e::iTexto * s, .color = e::ambar()}),
                    ui::label({.text = norvald::kCidadesPadrao[i].nome, .fontSize = e::tCorpo * s, .color = e::tinta(),
                               .maxLines = 1, .flexGrow = 1.0F}),
                    ui::label({.out = &r.hora, .text = "--:--", .fontSize = e::tTitulo * s,
                               .fontFamily = std::string(e::fonteSerifa), .color = e::tinta(), .maxLines = 1})),
            ui::label({.out = &r.relacao, .text = " ", .fontSize = e::tLegenda * s, .color = e::tinta3(),
                       .maxLines = 1}));
        // 25/12: cada relógio é uma peça que sobe do painel da ilha
        norvald::relevo::pedra(*peca, e::raioCartao * s);
        peca->setBackgroundFinish(norvald::relevo::alto(0.7F));
        addChild(std::move(peca));
      }
      atualizar();
      agendar();
    }

  private:
    struct Relogio {
      Glyph* ceu = nullptr;
      Label* hora = nullptr;
      Label* relacao = nullptr;
    };

    void atualizar() {
      const auto agora = std::chrono::system_clock::now();
      const std::chrono::time_zone* local = std::chrono::current_zone(); // segue a troca de fuso do sistema
      for (std::size_t i = 0; i < m_relogios.size(); ++i) {
        const auto l = norvald::lerFuso(norvald::kCidadesPadrao[i], *local, agora);
        if (!l) continue;
        m_relogios[i].ceu->setGlyph(l->dia ? "sun" : "moon");
        m_relogios[i].ceu->setColor(l->dia ? e::ambar() : e::tinta3());
        m_relogios[i].hora->setText(norvald::textoHora(*l));
        m_relogios[i].relacao->setText(norvald::textoRelacao(*l));
      }
    }

    // um disparo por virada de minuto: nada é refeito, só os textos
    void agendar() {
      using namespace std::chrono;
      const auto agora = system_clock::now();
      const auto falta = duration_cast<milliseconds>(floor<minutes>(agora) + minutes(1) - agora);
      m_timer.start(falta + milliseconds(50), [this] {
        atualizar();
        agendar();
        PanelManager::instance().refreshPanel("meio");
      });
    }

    std::array<Relogio, norvald::kCidadesPadrao.size()> m_relogios{};
    Timer m_timer;
  };

} // namespace

std::unique_ptr<Flex> norvald::montarRelogiosFuso(float escala) {
  auto fila = std::make_unique<RelogiosFuso>(escala);
  return fila;
}
