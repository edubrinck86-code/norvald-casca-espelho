#include "shell/norvald/ilha_tela.h"

#include "compositors/compositor_platform.h"
#include "config/config_service.h"
#include "idle/idle_inhibitor.h"
#include "shell/panel/panel_manager.h"
#include "system/brightness_service.h"
#include "system/gamma_service.h"
#include "theme/theme_service.h"
#include "ui/builders.h"
#include "ui/controls/image.h"
#include "ui/norvald_estilo.h"
#include "ui/norvald_relevo.h"

#include <cmath>

namespace e = norvald::estilo;
namespace r = norvald::relevo;

namespace norvald::ilha {

  namespace {
    constexpr std::array<ThemeMode, 3> kModos = {ThemeMode::Dark, ThemeMode::Light, ThemeMode::Auto};
    constexpr std::array<const char*, 3> kNomes = {"Escuro", "Claro", "Automático"};
    // mais para a direita, mais quente: em kelvin é o contrário
    constexpr float kFrio = 6000.0F;
    constexpr float kQuente = 2500.0F;

    std::size_t indiceDoModo(ThemeMode modo) {
      return modo == ThemeMode::Dark ? 0U : modo == ThemeMode::Light ? 1U : 2U;
    }

    void acertar(Toggle* chave, bool ligada) {
      if (chave != nullptr && chave->checked() != ligada) {
        chave->setChecked(ligada);
      }
    }
  } // namespace

  Tela::Tela(const ControlCenterServices& servicos) : m_svc(servicos), m_brilho(servicos.brightness, servicos.config) {}

  std::unique_ptr<Flex> Tela::create() {
    const float s = contentScale();
    m_brilho.setContentScale(s);
    m_brilho.setPanelCardOpacity(panelCardOpacity());
    auto raiz = ui::row(
        {.out = &m_raiz, .align = FlexAlign::Stretch, .gap = kVao * s}, novaColuna(s, &m_colBrilho), luz(s), tema(s)
    );
    m_colBrilho->addChild(cabeca(m_cabBrilho, "Brilho", s, kGrande));
    m_colBrilho->addChild(vao(16.0F * s));
    auto deles = m_brilho.create();
    deles->setParticipatesInLayout(false);
    m_colBrilho->addChild(
        ui::column({.out = &m_lugar, .align = FlexAlign::Stretch, .height = 0.0F, .flexGrow = 1.0F}, std::move(deles))
    );
    return raiz;
  }

  std::unique_ptr<Flex> Tela::createHeaderActions() {
    m_brilho.setContentScale(contentScale());
    return m_brilho.createHeaderActions();
  }

  std::unique_ptr<Flex> Tela::luz(float s) {
    auto c = novaColuna(s, &m_colLuz);
    c->addChild(cabeca(m_cabLuz, "Luz noturna", s));
    c->addChild(vao(18.0F * s));
    const auto chave = [&](std::string_view glifo, std::string nome, std::string detalhe, Toggle** out,
                           std::function<void(bool)> mudar) {
      Linha l;
      auto f = fila(l, glifo, std::move(nome), std::move(detalhe), s);
      f->addChild(ui::toggle({.out = out, .scale = s, .onChange = std::move(mudar)}));
      c->addChild(std::move(f));
      c->addChild(vao(12.0F * s));
    };
    chave("nightlight-on", "Luz noturna", "Menos azul à noite", &m_chaveLuz, [this](bool liga) {
      m_svc.nightLight->setEnabled(liga);
    });
    chave("nightlight-forced", "Ligada o tempo todo", "Também de dia", &m_chaveSempre, [this](bool liga) {
      m_svc.nightLight->setForceEnabled(liga);
    });
    chave("caffeine-on", "Cafeína", "Mantém a tela acesa", &m_chaveCafe, [this](bool liga) {
      if (m_svc.idleInhibitor != nullptr && m_svc.idleInhibitor->enabled() != liga) {
        m_svc.idleInhibitor->toggle();
      }
    });
    c->addChild(vao(8.0F * s));
    c->addChild(secao("Calor da cor", s));
    c->addChild(vao(10.0F * s));
    auto poco = ui::row(
        {.align = FlexAlign::Center, .gap = 12.0F * s, .paddingV = 8.0F * s, .paddingH = 16.0F * s},
        ui::glyph({.glyph = "nightlight-off", .glyphSize = 17.0F * s, .color = e::tintaCalma()}),
        ui::slider({
            .out = &m_calor,
            .minValue = 0.0F,
            .maxValue = 1.0F,
            .step = 0.02F,
            .trackHeight = Style::sliderTrackHeight * s,
            .thumbSize = Style::sliderThumbSize * s,
            .controlHeight = Style::controlHeight * s,
            .flexGrow = 1.0F,
            .onDragEnd =
                [this] {
                  const float k = kFrio + (kQuente - kFrio) * static_cast<float>(m_calor->value());
                  m_svc.config->setOverride(
                      {"nightlight", "temperature_night"}, static_cast<std::int64_t>(std::lround(k / 50.0F) * 50)
                  );
                },
        })
    );
    r::poco(*poco, 20.0F * s);
    c->addChild(std::move(poco));
    return c;
  }

  std::unique_ptr<Flex> Tela::tema(float s) {
    auto c = novaColuna(s, &m_colTema);
    c->addChild(cabeca(m_cabTema, "Tema", s));
    dizer(m_cabTema, kNomes[2], "Troca a barra, os apps e os ícones");
    c->addChild(vao(18.0F * s));
    std::vector<ui::SegmentedOption> modos;
    for (const char* nome : kNomes) {
      modos.push_back({.label = nome});
    }
    c->addChild(ui::segmented({
        .out = &m_modo,
        .options = std::move(modos),
        .fontSize = 13.0F,
        .scale = s,
        .equalSegmentWidths = true,
        .onChange =
            [this](std::size_t i) {
              if (!m_acertando && m_svc.theme != nullptr && i < kModos.size()) {
                m_svc.theme->setActiveMode(kModos[i]); // respeita o tema preso ao papel de parede favorito
              }
            },
    }));
    c->addChild(vao(22.0F * s));
    c->addChild(secao("Papel de parede", s));
    c->addChild(vao(12.0F * s));
    auto moldura = ui::button({
        .tooltip = "Trocar o papel de parede",
        .padding = 5.0F * s,
        .radius = 20.0F * s,
        .height = 0.0F,
        .flexGrow = 1.0F,
        .onClick = [] { PanelManager::instance().togglePanel("wallpaper"); },
    });
    moldura->setAlign(FlexAlign::Stretch);
    moldura->addChild(ui::image({.out = &m_papel, .fit = ImageFit::Cover, .radius = 15.0F * s, .flexGrow = 1.0F}));
    c->addChild(std::move(moldura));
    return c;
  }

  void Tela::setActive(bool active) { m_brilho.setActive(active); }

  void Tela::onClose() {
    m_brilho.onClose();
    m_raiz = m_colBrilho = m_colLuz = m_colTema = m_lugar = nullptr;
    m_cabBrilho = m_cabLuz = m_cabTema = {};
    m_chaveLuz = m_chaveSempre = m_chaveCafe = nullptr;
    m_calor = nullptr;
    m_modo = nullptr;
    m_papel = nullptr;
    m_papelVisto.clear();
  }

  void Tela::doUpdate(Renderer& renderer) {
    m_brilho.update(renderer);
    if (m_raiz == nullptr) {
      return;
    }
    if (m_svc.brightness != nullptr && !m_svc.brightness->displays().empty()) {
      const auto& telas = m_svc.brightness->displays();
      const auto ajustavel = std::ranges::find_if(telas, [](const auto& t) { return t.controllable; });
      const auto& tela = ajustavel != telas.end() ? *ajustavel : telas.front();
      dizer(m_cabBrilho, tela.controllable ? std::to_string(std::lround(tela.brightness * 100.0F)) + "%" : "Fixo",
            tela.controllable ? tela.label : "Esta tela não aceita ajuste por aqui");
    }
    const bool temLuz = m_svc.nightLight != nullptr && m_svc.platform != nullptr && m_svc.platform->hasGammaControl();
    m_chaveLuz->setEnabled(temLuz);
    m_chaveSempre->setEnabled(temLuz);
    m_calor->setEnabled(temLuz);
    if (temLuz) {
      const bool sempre = m_svc.nightLight->forceEnabled();
      const bool ligada = m_svc.nightLight->enabled();
      acertar(m_chaveLuz, ligada);
      acertar(m_chaveSempre, sempre);
      dizer(m_cabLuz, sempre ? "Ligada" : ligada ? "Só à noite" : "Desligada",
            sempre ? "O tempo todo" : ligada ? "Liga no pôr do sol, desliga ao nascer" : "A tela fica na cor dela");
      if (!m_calor->dragging()) {
        const auto k = static_cast<float>(m_svc.nightLight->nightTemperature());
        m_calor->setValue(std::clamp((k - kFrio) / (kQuente - kFrio), 0.0F, 1.0F));
      }
    }
    acertar(m_chaveCafe, m_svc.idleInhibitor != nullptr && m_svc.idleInhibitor->enabled());
    if (m_svc.theme != nullptr) {
      const std::size_t i = indiceDoModo(m_svc.theme->configuredMode());
      m_acertando = true;
      if (m_modo->selectedIndex() != i) {
        m_modo->setSelectedIndex(i);
      }
      m_acertando = false;
      m_cabTema.grande->setText(kNomes[i]);
    }
    mostrarPapel(renderer);
  }

  void Tela::mostrarPapel(Renderer& renderer) {
    const std::string caminho = m_svc.config->getPaletteWallpaperPath();
    if (caminho == m_papelVisto) {
      return;
    }
    m_papelVisto = caminho;
    if (caminho.empty()) {
      m_papel->setVisible(false);
      return;
    }
    m_papel->setVisible(true);
    m_papel->setAsyncReadyCallback([] { PanelManager::instance().requestRedraw(); });
    m_papel->setSourceFile(renderer, caminho, {.targetSize = 480, .mipmap = true});
  }

  void Tela::doLayout(Renderer& renderer, float largura, float altura) {
    if (m_raiz == nullptr) {
      return;
    }
    repartir({{m_colBrilho, 1.15F}, {m_colLuz, 1.0F}, {m_colTema, 1.0F}}, largura, contentScale());
    m_raiz->setSize(largura, altura);
    m_raiz->layout(renderer);
    m_brilho.layout(renderer, m_lugar->width(), m_lugar->height());
  }

} // namespace norvald::ilha
