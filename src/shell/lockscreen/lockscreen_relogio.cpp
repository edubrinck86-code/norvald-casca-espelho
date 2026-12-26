#include "shell/lockscreen/lockscreen_relogio.h"

#include "render/core/renderer.h"
#include "shell/lockscreen/lockscreen_relogio_texto.h"
#include "shell/norvald/norvald_estilo.h"
#include "ui/builders.h"
#include "ui/controls/flex.h"
#include "ui/controls/label.h"

#include <algorithm>
#include <chrono>
#include <ctime>

namespace lockscreen {

  namespace {
    namespace e = norvald::estilo;

    // Cores do v4 fixadas aqui (não em e::tinta2/e::cobre): o bloqueio é uma peça ousada própria e não deve mudar
    // se a paleta geral for retocada.
    inline ColorSpec papel() { return fixedColorSpec(e::rgb(0xefe6d4)); }
    inline ColorSpec tinta2() { return fixedColorSpec(e::rgb(0xc3b8a6)); }
    // o bloqueio é sempre escuro: no claro o destaque vem escurecido, então clareia para ler sobre o papel de parede
    inline ColorSpec cobre() { return e::claro() ? fixedColorSpec(e::corDestaqueClara(0.55F)) : e::cobre(); }

    constexpr const char* kSerifa = "Libre Caslon Text";
    constexpr float kTamanhoHora = 118.0F;
    constexpr float kTamanhoData = 19.0F;
    constexpr float kTamanhoFrase = 16.0F;
    constexpr float kLarguraFrase = 280.0F; // ~30ch do protótipo
    constexpr float kLarguraFilete = 36.0F;
    constexpr float kOpacidadeFilete = 0.6F;

    std::tm agoraLocal() {
      const std::time_t t = std::time(nullptr);
      std::tm tm{};
      localtime_r(&t, &tm);
      return tm;
    }
  } // namespace

  std::unique_ptr<Flex> LockscreenRelogio::montar() {
    auto filete = [] {
      return ui::box({
          .fill = cobre(),
          .width = kLarguraFilete,
          .height = 1.0F,
          .opacity = kOpacidadeFilete,
      });
    };

    auto frase = ui::flex(
        FlexDirection::Vertical,
        {
            .align = FlexAlign::Center,
            .gap = 12.0F,
            .widthPolicy = FlexSizePolicy::Content,
            .heightPolicy = FlexSizePolicy::Content,
        }
    );
    frase->addChild(filete());
    frase->addChild(
        ui::label({
            .text = std::string("<i>") + relogio_texto::kFrase + "</i>",
            .fontSize = kTamanhoFrase,
            .fontFamily = kSerifa,
            .color = tinta2(),
            .maxWidth = kLarguraFrase,
            .maxLines = 3,
            .textAlign = TextAlign::Center,
            .configure = [](Label& label) { label.setUseMarkup(true); },
        })
    );
    frase->addChild(filete());

    auto raiz = ui::flex(
        FlexDirection::Vertical,
        {
            .out = &m_raiz,
            .align = FlexAlign::Center,
            .justify = FlexJustify::Start,
            .gap = 8.0F,
            .widthPolicy = FlexSizePolicy::Content,
            .heightPolicy = FlexSizePolicy::Content,
            .configure = [](Flex& flex) { flex.setZIndex(2); },
        }
    );
    raiz->addChild(
        ui::label({
            .out = &m_hora,
            .text = std::string("--:--"),
            .fontSize = kTamanhoHora,
            .fontFamily = kSerifa,
            .fontFeatures = std::string("onum"), // números de livro; se a fonte não os tiver, o Pango cai nos normais
            .color = papel(),
            .maxLines = 1,
            .textAlign = TextAlign::Center,
        })
    );
    raiz->addChild(
        ui::label({
            .out = &m_data,
            .text = std::string(""),
            .fontSize = kTamanhoData,
            .fontFamily = kSerifa,
            .color = tinta2(),
            .maxLines = 1,
            .textAlign = TextAlign::Center,
            .configure = [](Label& label) { label.setUseMarkup(true); },
        })
    );
    raiz->addChild(ui::box({.height = 18.0F})); // 8 de gap + 18 = 26 entre a data e o primeiro filete
    raiz->addChild(std::move(frase));
    atualizar();
    return raiz;
  }

  bool LockscreenRelogio::atualizar() {
    if (m_hora == nullptr || m_data == nullptr) {
      return false;
    }
    const std::tm tm = agoraLocal();
    std::string hora = relogio_texto::hora(tm);
    std::string data = "<i>" + relogio_texto::dataExtensa(tm) + "</i>";
    if (hora == m_textoHora && data == m_textoData) {
      return false;
    }
    m_textoHora = std::move(hora);
    m_textoData = std::move(data);
    m_hora->setText(m_textoHora);
    m_data->setText(m_textoData);
    return true;
  }

  void LockscreenRelogio::armarTimer() {
    const auto espera = relogio_texto::ateProximoMinuto(std::time(nullptr));
    m_timer.start(espera, [this] {
      if (atualizar() && m_aoMudar) {
        m_aoMudar();
      }
      armarTimer();
    });
  }

  void LockscreenRelogio::ligarTimer(std::function<void()> aoMudar) {
    m_aoMudar = std::move(aoMudar);
    if (!m_timer.active()) {
      armarTimer();
    }
  }

  void LockscreenRelogio::desligarTimer() { m_timer.stop(); }

  void LockscreenRelogio::definirVisivel(bool visivel) {
    if (m_raiz != nullptr) {
      m_raiz->setVisible(visivel);
    }
  }

  void LockscreenRelogio::arrumar(
      Renderer& renderer, float larguraTela, float alturaTela, float limiteInferior, float margem
  ) {
    if (m_raiz == nullptr) {
      return;
    }
    const LayoutSize tamanho =
        m_raiz->measure(renderer, LayoutConstraints::available(std::max(0.0F, larguraTela - 2.0F * margem), alturaTela));
    const float x = (larguraTela - tamanho.width) * 0.5F;
    const float desejado = alturaTela * 0.38F - tamanho.height * 0.5F;
    const float y = std::max(margem, std::min(desejado, limiteInferior - tamanho.height));
    m_raiz->arrange(renderer, LayoutRect{x, y, tamanho.width, tamanho.height});
  }

} // namespace lockscreen
