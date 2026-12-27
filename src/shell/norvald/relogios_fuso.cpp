#include "shell/norvald/relogios_fuso.h"

#include "core/timer_manager.h"
#include "shell/norvald/fuso_logica.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"
#include "ui/norvald_estilo.h"
#include "ui/norvald_relevo.h"

#include <array>
#include <chrono>

namespace e = norvald::estilo;

namespace {

  class RelogiosFuso : public Flex {
  public:
    explicit RelogiosFuso(float s) {
      setDirection(FlexDirection::Vertical);
      setAlign(FlexAlign::Stretch);
      setGap(10.0F * s);
      for (std::size_t i = 0; i < m_relogios.size(); i += 2) {
        auto par = ui::row({.align = FlexAlign::Stretch, .gap = 10.0F * s});
        par->addChild(peca(i, s));
        par->addChild(peca(i + 1, s));
        addChild(std::move(par));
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

    std::unique_ptr<Flex> peca(std::size_t i, float s) {
      Relogio& r = m_relogios[i];
      auto p = ui::column(
          {.align = FlexAlign::Stretch,
           .gap = 2.0F * s,
           .paddingV = 10.0F * s,
           .paddingH = 14.0F * s,
           .width = 0.0F,
           .flexGrow = 1.0F},
          ui::row(
              {.align = FlexAlign::Center, .gap = 7.0F * s},
              ui::glyph({.out = &r.ceu, .glyph = "sun", .glyphSize = 14.0F * s, .color = e::tintaCalma()}),
              ui::label({
                  .text = norvald::kCidadesPadrao[i].nome,
                  .fontSize = 12.5F * s,
                  .color = e::tintaCalma(),
                  .maxLines = 1,
                  .flexGrow = 1.0F,
              })
          ),
          ui::row(
              {.align = FlexAlign::Center, .justify = FlexJustify::SpaceBetween, .gap = 6.0F * s},
              ui::label({
                  .out = &r.hora,
                  .text = "--:--",
                  .fontSize = 21.0F * s,
                  .fontWeight = FontWeight::Normal,
                  .fontFamily = std::string(e::kLetraTitulo),
                  .color = e::tinta(),
                  .maxLines = 1,
              }),
              ui::label({
                  .out = &r.relacao,
                  .text = " ",
                  .fontSize = 11.5F * s,
                  .color = e::tintaCalma(),
                  .maxLines = 1,
                  .ellipsize = TextEllipsize::End,
              })
          )
      );
      norvald::relevo::poco(*p, 16.0F * s, 0.7F);
      return p;
    }

    void atualizar() {
      const auto agora = std::chrono::system_clock::now();
      const std::chrono::time_zone* local = std::chrono::current_zone(); // segue a troca de fuso do sistema
      for (std::size_t i = 0; i < m_relogios.size(); ++i) {
        const auto l = norvald::lerFuso(norvald::kCidadesPadrao[i], *local, agora);
        if (!l) {
          continue;
        }
        m_relogios[i].ceu->setGlyph(l->dia ? "sun" : "moon");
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
        PanelManager::instance().refresh();
      });
    }

    std::array<Relogio, norvald::kCidadesPadrao.size()> m_relogios{};
    Timer m_timer;
  };

} // namespace

std::unique_ptr<Flex> norvald::montarRelogiosFuso(float escala) { return std::make_unique<RelogiosFuso>(escala); }
