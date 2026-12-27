#include "shell/norvald/ilha_musica.h"

#include "pipewire/pipewire_service.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"
#include "ui/controls/scroll_view.h"
#include "ui/controls/slider.h"
#include "ui/norvald_estilo.h"
#include "ui/norvald_relevo.h"

#include <algorithm>
#include <cmath>

namespace e = norvald::estilo;

namespace norvald::ilha {

  Musica::Musica(const ControlCenterServices& servicos, WaylandConnection* wayland, RenderContext* desenho)
      : m_svc(servicos),
        m_tocando(servicos.mpris, servicos.httpClient, servicos.spectrum, servicos.config, wayland, desenho) {}

  std::unique_ptr<Flex> Musica::create() {
    const float s = contentScale();
    m_tocando.setContentScale(s);
    m_tocando.setPanelCardOpacity(panelCardOpacity());
    auto deles = m_tocando.create();
    deles->setParticipatesInLayout(false);
    auto saida = novaColuna(s, &m_colSaida);
    saida->addChild(cabeca(m_cab, "Tocar em", s, 26.0F));
    saida->addChild(vao(16.0F * s));
    saida->addChild(ui::scrollView({
        .out = &m_lista,
        .contentScale = s,
        .fillWidth = true,
        .height = 0.0F,
        .flexGrow = 1.0F,
        .configure = [s](ScrollView& rolagem) { rolagem.content()->setGap(12.0F * s); },
    }));
    saida->addChild(vao(18.0F * s));
    saida->addChild(secao("Volume", s));
    saida->addChild(vao(12.0F * s));
    auto poco = ui::row(
        {.align = FlexAlign::Center, .gap = 12.0F * s, .paddingV = 10.0F * s, .paddingH = 16.0F * s},
        ui::glyph({.glyph = "volume-high", .glyphSize = 17.0F * s, .color = e::tintaCalma()}),
        ui::slider({
            .out = &m_volume,
            .minValue = 0.0F,
            .maxValue = 1.0F,
            .step = 0.01F,
            .controlHeight = Style::controlHeight * s,
            .flexGrow = 1.0F,
            .onValueChanged =
                [this](double valor) {
                  const AudioNode* onde = m_svc.audio != nullptr ? m_svc.audio->defaultSink() : nullptr;
                  if (!m_acertando && onde != nullptr) {
                    m_svc.audio->setSinkVolume(onde->id, static_cast<float>(valor));
                  }
                },
        })
    );
    norvald::relevo::poco(*poco, 20.0F * s);
    saida->addChild(std::move(poco));
    return ui::row(
        {.out = &m_raiz, .align = FlexAlign::Stretch, .gap = kVao * s},
        ui::column({.out = &m_lugar, .align = FlexAlign::Stretch}, std::move(deles)), std::move(saida)
    );
  }

  std::unique_ptr<Flex> Musica::createHeaderActions() {
    m_tocando.setContentScale(contentScale());
    return m_tocando.createHeaderActions();
  }

  void Musica::onFrameTick(float deltaMs, Renderer& renderer) { m_tocando.onFrameTick(deltaMs, renderer); }
  void Musica::setActive(bool active) { m_tocando.setActive(active); }
  bool Musica::dismissTransientUi() { return m_tocando.dismissTransientUi(); }

  void Musica::onClose() {
    m_tocando.onClose();
    m_raiz = m_lugar = m_colSaida = nullptr;
    m_lista = nullptr;
    m_volume = nullptr;
    m_cab = {};
    m_listado.clear();
  }

  void Musica::listar() {
    if (m_lista == nullptr || m_svc.audio == nullptr) {
      return;
    }
    const AudioState& estado = m_svc.audio->state();
    std::string chave = std::to_string(estado.defaultSinkId);
    for (const auto& um : estado.sinks) {
      chave += "\n" + std::to_string(um.id) + (um.available ? "+" : "-") + audioDeviceLabel(um);
    }
    if (chave == m_listado) {
      return;
    }
    m_listado = std::move(chave);
    Flex* lista = m_lista->content();
    while (!lista->children().empty()) {
      lista->removeChild(lista->children().front().get());
    }
    for (const auto& um : estado.sinks) {
      const bool escolhido = um.id == estado.defaultSinkId;
      if (!um.available && !escolhido) {
        continue;
      }
      Linha l;
      auto b = linha(l, "device-speaker", audioDeviceLabel(um), escolhido ? "Em uso" : "", contentScale(),
                     [this, id = um.id] {
                       m_svc.audio->setDefaultSink(id);
                       PanelManager::instance().refresh();
                     });
      b->setTooltip(audioDeviceLabel(um));
      acender(*l.circulo, l.glifo, escolhido);
      lista->addChild(std::move(b));
    }
  }

  void Musica::doUpdate(Renderer& renderer) {
    m_tocando.update(renderer);
    if (m_raiz == nullptr) {
      return;
    }
    listar();
    const AudioNode* onde = m_svc.audio != nullptr ? m_svc.audio->defaultSink() : nullptr;
    m_volume->setEnabled(onde != nullptr);
    if (onde == nullptr) {
      dizer(m_cab, "Sem saída", "Nenhum aparelho de som ligado");
      return;
    }
    dizer(m_cab, audioDeviceLabel(*onde), "Volume em " + std::to_string(std::lround(onde->volume * 100.0F)) + "%");
    if (!m_volume->dragging()) {
      m_acertando = true;
      m_volume->setValue(std::clamp(onde->volume, 0.0F, 1.0F));
      m_acertando = false;
    }
  }

  void Musica::doLayout(Renderer& renderer, float largura, float altura) {
    if (m_raiz == nullptr) {
      return;
    }
    repartir({{m_lugar, 1.75F}, {m_colSaida, 1.0F}}, largura, contentScale());
    m_raiz->setSize(largura, altura);
    m_raiz->layout(renderer);
    m_tocando.layout(renderer, m_lugar->width(), m_lugar->height());
  }

} // namespace norvald::ilha
