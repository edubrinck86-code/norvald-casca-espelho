#include "shell/norvald/rapido_panel.h"
#include "shell/norvald/rede_formulario.h"

#include "shell/norvald/acabamento.h"
#include "shell/norvald/botao_cobre.h"
#include "shell/norvald/efeito_toque.h"

#include "dbus/bluetooth/bluetooth_service.h"
#include "dbus/network/inetwork_service.h"
#include "dbus/upower/upower_service.h"
#include "ipc/ipc_service.h"
#include "ui/controls/slider.h"
#include "config/config_service.h"
#include "idle/idle_inhibitor.h"
#include "notification/notification_manager.h"
#include "pipewire/pipewire_service.h"
#include "shell/norvald/listas_conexao.h"
#include "shell/norvald/norvald_estilo.h"
#include "render/animation/animation_manager.h"
#include "render/scene/input_area.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/norvald/padroes.h"
#include "shell/bar/widgets/tray_widget.h"
#include "shell/tray/tray_settings.h"
#include "shell/panel/panel_manager.h"
#include "system/brightness_service.h"
#include "system/gamma_service.h"
#include "ui/builders.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <memory>
#include <vector>

namespace e = norvald::estilo;

namespace {

  std::string porcento(double valor) { return std::to_string(static_cast<int>(std::lround(valor))) + "%"; }

  // 22/12/2026: a bateria do rodapé é um medidor (padroes::medidor) em vez de texto
  constexpr float kLarguraMedidorBateria = 44.0F;

  void desenharMedidorBateria(Flex* alvo, float escala, double percentual) {
    if (alvo == nullptr) {
      return;
    }
    const float f = std::clamp(static_cast<float>(percentual) / 100.0F, 0.0F, 1.0F);
    alvo->clearChildren();
    alvo->addChild(norvald::padroes::medidor(f, kLarguraMedidorBateria * escala, escala,
                                                         norvald::padroes::tomDaFracao(f)));
  }

} // namespace

NorvaldRapidoPanel::NorvaldRapidoPanel(ControlCenterServices services) : m_svc(services) {
  m_pomodoro.aoMudar([] { PanelManager::instance().refreshPanel("rapido"); });
}

NorvaldRapidoPanel::~NorvaldRapidoPanel() = default;

float NorvaldRapidoPanel::preferredWidth() const { return scaled(e::larguraRapido); }

// o teto; a altura de verdade vem de measureContentHeight
float NorvaldRapidoPanel::preferredHeight() const { return scaled(680.0F); }

float NorvaldRapidoPanel::measureContentHeight(Renderer& renderer, float contentWidth) {
  if (m_raiz == nullptr) {
    return 0.0F;
  }
  // tira a altura que o doLayout deu, para a raiz dizer a natural (como o painel do polkit)
  m_raiz->setSize(contentWidth, 0.0F);
  LayoutConstraints c;
  c.setExactWidth(contentWidth);
  return m_raiz->measure(renderer, c).height;
}

std::unique_ptr<Flex> NorvaldRapidoPanel::deslizante(
    const char* glyph, const char* titulo, Glyph** icone, Slider** slider, std::function<void(double)> aoMudar,
    double maximo
) {
  const float s = contentScale();
  return ui::row(
      {.align = FlexAlign::Center, .gap = e::e3 * s, .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s, .fill = e::cartao(),
       .radius = e::raioCartao * s, .border = e::linha(), .borderWidth = 1.0F},
      ui::row(
          {.align = FlexAlign::Center, .justify = FlexJustify::Center, .fill = e::quadro(), .radius = e::raioQuadro * s,
           .width = e::ladoQuadro * s, .height = e::ladoQuadro * s},
          ui::glyph({.out = icone, .glyph = glyph, .glyphSize = e::iBotao * s, .color = e::tinta()})
      ),
      ui::column(
          // 14/12: Stretch põe o rótulo à esquerda e a barra na largura toda, como no protótipo (estava centralizado)
          {.align = FlexAlign::Stretch, .gap = e::e1 * s, .flexGrow = 1.0F},
          ui::label({.text = titulo, .fontSize = e::tSubtitulo * s, .fontWeight = FontWeight::SemiBold, .color = e::tinta()}),
          ui::slider(
              {.out = slider, .minValue = 0.0, .maxValue = maximo, .step = 1.0, .trackHeight = 4 * s,
               .thumbSize = 15 * s, .onValueChanged = std::move(aoMudar),
               .configure = [](Slider& sl) {
                 const Color cheio = norvald::acabamento::verdeFosco();
                 sl.setColors(e::porModoCor(e::rgb(0xe2eeda, 0.22F), e::rgb(e::kLinhaClara, 0.22F)), cheio, lerpColor(cheio, rgba(1.0F, 1.0F, 1.0F, 1.0F), 0.18F));
               }}
          )
      )
  );
}

std::unique_ptr<Button> NorvaldRapidoPanel::interruptor(
    Qual qual, const char* glyph, const char* titulo, std::function<void()> aoClicar, std::function<void()> aoAbrir
) {
  const float s = contentScale();
  Interruptor& it = m_interruptores[qual];
  const bool comLista = static_cast<bool>(aoAbrir);
  auto botao = ui::button(
      {.out = &it.botao, .contentAlign = ButtonContentAlign::Start, .customPalette = norvald::paletas::cartao(),
       .paddingV = e::e2 * s, .paddingH = e::e4 * s, .gap = e::e3 * s, .radius = e::raioCartao * s,
       .height = e::alturaInterruptor * s,
       .flexGrow = 1.0F, .onClick = comLista ? std::move(aoAbrir) : aoClicar}
  );
  auto quadro = ui::row(
      {.out = &it.quadro, .align = FlexAlign::Center, .justify = FlexJustify::Center, .fill = e::quadro(),
       .radius = e::raioQuadro * s, .width = e::ladoQuadro * s, .height = e::ladoQuadro * s},
      ui::box({.out = &it.placa, .width = e::ladoQuadro * s, .height = e::ladoQuadro * s, .visible = false,
               .participatesInLayout = false,
               .configure = [s](Box& b) { b.setStyle(norvald::acabamento::quadroLigado(Radii{e::raioQuadro * s})); }}),
      ui::glyph({.out = &it.icone, .glyph = glyph, .glyphSize = e::iLista * s, .color = e::tinta()})
  );
  if (comLista) {
    // o quadro é a chave: o clique nele liga/desliga e não chega ao cartão (que abre a lista)
    botao->addChild(ui::inputArea({.propagateEvents = false, .tooltip = std::string("Ligar ou desligar"),
                                   .width = e::ladoQuadro * s, .height = e::ladoQuadro * s,
                                   .onClick = [aoClicar](const InputArea::PointerData&) { aoClicar(); }},
                                  std::move(quadro)));
  } else {
    botao->addChild(std::move(quadro));
  }
  botao->addChild(ui::column(
      {.align = FlexAlign::Start, .gap = 1 * s, .flexGrow = 1.0F},
      ui::label({.text = titulo, .fontSize = e::tCorpo * s, .color = e::tinta(), .maxLines = 1}),
      ui::label({.out = &it.estado, .text = "", .fontSize = e::tLegenda * s, .color = e::tinta3(), .maxLines = 1})
  ));
  if (comLista) {
    botao->addChild(ui::glyph({.glyph = "chevron-right", .glyphSize = e::iTexto * s, .color = e::tinta3()}));
  }
  // v4: o cartão afunda a .96 ao apertar e o quadro do ícone estica (a "bolinha" do toggle), voltando com mola
  botao->setOnPress([this, b = botao.get(), q = it.quadro](float, float, bool apertado) {
    norvald::efeito::aperto(m_animations, b, q, apertado);
  });
  return botao;
}

std::unique_ptr<Flex> NorvaldRapidoPanel::linha(
    const char* glyph, const char* titulo, Label** texto, Label** detalhe, Button** botao, const char* rotulo,
    bool principal, std::function<void()> aoClicar
) {
  const float s = contentScale();
  auto l = ui::row(
      {.align = FlexAlign::Center, .gap = e::e3 * s, .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s, .fill = e::cartao(),
       .radius = e::raioCartao * s, .border = e::linha(), .borderWidth = 1.0F},
      ui::glyph({.glyph = glyph, .glyphSize = e::iBotao * s, .color = e::tinta2()})
  );
  auto meio = ui::row({.align = FlexAlign::Center, .gap = e::e2 * s, .flexGrow = 1.0F});
  meio->addChild(ui::label({.out = texto, .text = titulo, .fontSize = e::tCorpo * s, .color = e::tinta(), .maxLines = 1}));
  if (detalhe != nullptr) {
    meio->addChild(ui::label({.out = detalhe, .text = "", .fontSize = e::tLegenda * s, .color = e::tinta3(), .maxLines = 1}));
  }
  l->addChild(std::move(meio));
  auto b = ui::button(
      {.out = botao, .text = rotulo, .fontSize = e::tLegenda * s, .customPalette = norvald::efeito::paletaBotao(principal),
       .paddingV = e::e2 * s, .paddingH = e::e3 * s, .radius = 10 * s, .onClick = std::move(aoClicar)}
  );
  norvald::efeito::prepararBotao([this] { return m_animations; }, *b);
  l->addChild(std::move(b));
  return l;
}

std::unique_ptr<Button> NorvaldRapidoPanel::icone(const char* glyph, const char* dica, std::function<void()> aoClicar) {
  const float s = contentScale();
  return ui::button(
      {.glyph = glyph, .glyphSize = e::iBotao * s, .customPalette = norvald::paletas::icone(), .tooltip = dica,
       .radius = 10 * s, .width = e::ladoIcone * s, .height = e::ladoIcone * s,
       .onClick = std::move(aoClicar)}
  );
}

void NorvaldRapidoPanel::create() {
  const float s = contentScale();
  m_interruptores = {};

  // 22/12: régua (8 entre os blocos; era 12, e na tela do Mac a página passava do dock)
  auto raiz = ui::column({.out = &m_raiz, .align = FlexAlign::Stretch, .gap = e::rGrupo * s});

  const double tetoVolume =
      m_svc.config != nullptr ? static_cast<double>(maxAudioVolume(m_svc.config->config().audio)) * 100.0 : 100.0;
  raiz->addChild(deslizante("volume", "Volume", &m_iconeVolume, &m_volume, [this](double v) {
    if (!m_sincronizando && m_svc.audio != nullptr) {
      m_svc.audio->setVolume(static_cast<float>(v / 100.0));
    }
  }, tetoVolume));
  raiz->addChild(deslizante("brightness", "Brilho", nullptr, &m_brilho, [this](double v) {
    if (!m_sincronizando && m_svc.brightness != nullptr) {
      m_svc.brightness->setAllBrightness(static_cast<float>(v / 100.0));
    }
  }));

  // .rp-grade: linha em cima e 6 px de folga
  raiz->addChild(ui::separator({.color = e::linha(), .thickness = 1.0F, .spacing = 0.0F}));
  auto par = [&](std::unique_ptr<Button> a, std::unique_ptr<Button> b) {
    auto r = ui::row({.align = FlexAlign::Stretch, .gap = e::e2 * s});
    r->addChild(std::move(a));
    r->addChild(std::move(b));
    return r;
  };
  raiz->addChild(par(
      interruptor(WiFi, "wifi", "Wi-Fi", [this] {
        if (m_svc.network != nullptr) {
          m_svc.network->setWirelessEnabled(!m_svc.network->state().wirelessEnabled);
        }
      }, [this] { abrirLista(WiFi); }),
      interruptor(Bluetooth, "bluetooth", "Bluetooth", [this] {
        if (m_svc.bluetooth != nullptr) {
          m_svc.bluetooth->setPowered(!m_svc.bluetooth->state().powered);
        }
      }, [this] { abrirLista(Bluetooth); })
  ));
  // a lista do Wi-Fi ou do Bluetooth abre aqui, logo embaixo dos dois cartões
  raiz->addChild(ui::column({.out = &m_listaFlex, .align = FlexAlign::Stretch, .gap = e::e1 * s, .padding = e::e2 * s,
                             .fill = e::cartao(), .radius = e::raioCartao * s, .border = e::linha(),
                             .borderWidth = 1.0F, .visible = false}));
  m_listaAssinatura.clear();
  raiz->addChild(par(
      interruptor(NaoPerturbe, "bell", "Não perturbe", [this] {
        if (m_svc.notifications != nullptr) {
          m_svc.notifications->toggleDoNotDisturb();
          PanelManager::instance().refreshPanel("rapido");
        }
      }),
      interruptor(LuzNoturna, "nightlight-off", "Luz noturna", [this] {
        if (m_svc.nightLight != nullptr) {
          m_svc.nightLight->toggleEnabled();
          PanelManager::instance().refreshPanel("rapido");
        }
      })
  ));
  // G6 (20/12): o Microfone saiu daqui; o mudo fica em Central > Som e o indicador na barra aparece com app gravando
  raiz->addChild(linha("volume-2", "Saída", &m_saida, nullptr, nullptr, "Trocar", false, [this] { trocarSaida(); }));
  raiz->addChild(linha("clock", "Pomodoro", nullptr, &m_pomodoroDetalhe, &m_pomodoroBotao, "Começar", true, [this] {
    if (m_pomodoro.rodando()) {
      m_pomodoro.parar();
    } else {
      m_pomodoro.comecar();
    }
  }));

  raiz->addChild(linha("coffee", "Cafeína", nullptr, &m_cafeinaDetalhe, &m_cafeinaBotao, "Ligar", false, [this] {
    if (m_svc.idleInhibitor != nullptr) {
      m_svc.idleInhibitor->toggle();
      PanelManager::instance().refreshPanel("rapido");
    }
  }));

  // .rp-pe: linha em cima, bateria à esquerda, Configurações / Bloquear / Desligar à direita
  raiz->addChild(ui::separator({.color = e::linha(), .thickness = 1.0F, .spacing = 0.0F}));
  // medidor ~44 px + "NN%" em 11.5 px; o estado vira só um raio quando carregando (m_iconeBateria é o raio)
  m_escalaBateria = s;
  auto pe = ui::row(
      {.align = FlexAlign::Center, .gap = e::e2 * s},
      ui::row({.out = &m_medidorBateria, .align = FlexAlign::Center, .width = kLarguraMedidorBateria * s}),
      ui::label({.out = &m_bateria, .text = "", .fontSize = e::tLegenda * s, .color = e::tinta3()}),
      ui::glyph({.out = &m_iconeBateria, .glyph = "bolt", .glyphSize = e::iTexto * s, .color = e::tinta3(),
                 .visible = false}),
      ui::row({.flexGrow = 1.0F})
  );
  // 22/12 (ele: a ilha sozinha): o chip da direita saiu do topo e a bandeja dos apps mora aqui
  if (m_svc.tray != nullptr && m_svc.config != nullptr) {
    auto op = tray::resolvedTrayOptions(*m_svc.config).options;
    op.drawerMode = false;
    op.panelGridMode = true;
    op.panelGridColumns = 5;
    op.inlineEntryGap = e::rGrupo;
    op.customItemSize = e::iLista;
    m_bandeja = std::make_unique<TrayWidget>(*m_svc.config, m_svc.tray, std::move(op));
    m_bandeja->setContentScale(s);
    m_bandeja->setAnimationManager(m_animations);
    m_bandeja->setUpdateCallback([] {
      PanelManager::instance().requestUpdateOnly();
      PanelManager::instance().requestLayout();
    });
    m_bandeja->setRedrawCallback([] { PanelManager::instance().requestRedraw(); });
    m_bandeja->setFrameTickRequestCallback([] { PanelManager::instance().requestFrameTick(); });
    m_bandeja->create();
    pe->addChild(m_bandeja->releaseRoot());
  }
  // Configurações: a Central nativa (14/12); a janela antiga da Noctalia saiu (R13)
  pe->addChild(icone("settings", "Configurações", [this] {
    PanelManager::instance().closePanelById("rapido");
    executar("panel-open central");
  }));
  pe->addChild(icone("lock", "Bloquear (Ctrl+Cmd+Q)", [this] {
    PanelManager::instance().closePanelById("rapido");
    executar("session lock");
  }));
  pe->addChild(icone("power", "Desligar, reiniciar ou suspender", [this] {
    PanelManager::instance().closePanelById("rapido");
    executar("panel-toggle session");
  }));
  raiz->addChild(std::move(pe));

  setRoot(std::move(raiz));
}

void NorvaldRapidoPanel::onOpen(std::string_view /*context*/) {
  if (m_raiz == nullptr) {
    return;
  }
  // v4: o conteúdo chega em ondas curtas (40 ms entre blocos) e a bateria sobe de 0, uma vez por abertura
  if (m_cascataId != 0 && m_animations != nullptr) {
    m_animations->cancel(m_cascataId);
  }
  m_cascataId = norvald::efeito::cascata(m_animations, m_raiz, contentScale());
  if (m_svc.upower != nullptr && m_svc.upower->state().isPresent && m_bateria != nullptr) {
    if (m_contadorId != 0 && m_animations != nullptr) {
      m_animations->cancel(m_contadorId);
    }
    m_contando = true;
    m_contadorId = norvald::efeito::contar(
        m_animations, m_raiz, static_cast<int>(std::lround(m_svc.upower->state().percentage)),
        [this](int v) { mostrarBateria(v); }, [this] {
          m_contando = false;
          m_contadorId = 0;
        });
    if (m_contadorId == 0) {
      m_contando = false; // sem gerenciador de animação: doUpdate mostra o número de uma vez
    }
  }
}

void NorvaldRapidoPanel::mostrarBateria(int percentual) {
  if (m_bateria != nullptr) {
    m_bateria->setText(std::to_string(percentual) + "%");
  }
  desenharMedidorBateria(m_medidorBateria, m_escalaBateria, percentual);
}

void NorvaldRapidoPanel::onClose() {
  if (m_animations != nullptr) {
    m_animations->cancel(m_cascataId);
    m_animations->cancel(m_contadorId);
  }
  m_cascataId = m_contadorId = 0;
  m_contando = false;
  m_raiz = nullptr;
  m_volume = m_brilho = nullptr;
  m_iconeVolume = m_iconeBateria = nullptr;
  m_medidorBateria = nullptr;
  m_saida = m_pomodoroDetalhe = m_bateria = nullptr;
  m_pomodoroBotao = nullptr;
  m_cafeinaDetalhe = nullptr;
  m_cafeinaBotao = nullptr;
  m_bandeja.reset();
  m_interruptores = {};
  m_listaFlex = nullptr;
  m_lista = Total;
  clearReleasedRoot();
}

void NorvaldRapidoPanel::prepararBandeja(Renderer& renderer) {
  if (m_bandeja != nullptr && m_bandeja->root() != nullptr) {
    m_bandeja->layout(renderer, e::larguraRapido * contentScale(), e::ladoIcone * contentScale());
  }
}

void NorvaldRapidoPanel::doLayout(Renderer& renderer, float width, float height) {
  if (m_raiz == nullptr) {
    return;
  }
  prepararBandeja(renderer);
  m_raiz->setSize(width, height);
  m_raiz->layout(renderer);
}

void NorvaldRapidoPanel::pintarInterruptor(Qual qual, bool ligado, const std::string& glyph, const std::string& estado) {
  Interruptor& it = m_interruptores[qual];
  if (it.quadro == nullptr) {
    return;
  }
  // v4: o ligado é cobre cheio (.sw.on), com o ícone escuro por cima; a troca assenta com mola
  it.quadro->setFill(ligado ? e::transparente() : e::quadro());
  if (it.placa != nullptr) {
    it.placa->setVisible(ligado);
    if (ligado) {
      it.placa->setFill(e::cobre());
      it.placa->setRadius(e::raioQuadro * contentScale());
    }
  }
  if (it.pintado && it.ligado != ligado) {
    norvald::efeito::assenta(m_animations, it.quadro);
  }
  it.pintado = true;
  it.ligado = ligado;
  it.icone->setColor(ligado ? e::sobreDestaque() : e::tinta());
  it.icone->setGlyph(glyph);
  it.estado->setText(estado);
}

void NorvaldRapidoPanel::doUpdate(Renderer& renderer) {
  if (m_raiz == nullptr) {
    return;
  }
  if (m_bandeja != nullptr && m_bandeja->root() != nullptr) {
    m_bandeja->update(renderer);
  }

  // Slider::setValue chama o aoMudar na hora; sem a guarda, mostrar o volume o regravava no PipeWire,
  // que refazia a lista de saídas e soltava o ponteiro `saida` (bad_alloc ao abrir, 13/12/2026)
  m_sincronizando = true;

  // som: copia o que precisa antes de mexer no deslizante
  if (m_svc.audio != nullptr) {
    if (const AudioNode* saida = m_svc.audio->defaultSink(); saida != nullptr) {
      const double teto = m_svc.config != nullptr
                              ? static_cast<double>(maxAudioVolume(m_svc.config->config().audio)) * 100.0
                              : 100.0;
      const double volume = std::clamp(saida->volume * 100.0, 0.0, teto);
      const bool mudo = saida->muted;
      const std::string nome = audioDeviceLabel(*saida);
      if (m_volume != nullptr && !m_volume->dragging()) {
        m_volume->setValue(volume);
      }
      if (m_iconeVolume != nullptr) {
        m_iconeVolume->setGlyph(mudo ? "volume-off" : "volume");
      }
      if (m_saida != nullptr) {
        m_saida->setText("Saída: " + nome);
      }
    }
  }

  // brilho
  if (m_svc.brightness != nullptr && m_brilho != nullptr && !m_brilho->dragging()) {
    for (const auto& tela : m_svc.brightness->displays()) {
      if (tela.controllable) {
        m_brilho->setValue(std::clamp(tela.brightness * 100.0, 0.0, 100.0));
        break;
      }
    }
  }

  // rede
  if (m_svc.network != nullptr) {
    const auto& rede = m_svc.network->state();
    const std::string estado = !rede.wirelessEnabled ? "desligado"
                               : (rede.connected && !rede.ssid.empty()) ? rede.ssid
                                                                         : "ligado";
    pintarInterruptor(WiFi, rede.wirelessEnabled, rede.wirelessEnabled ? "wifi" : "wifi-off", estado);
  }
  if (m_svc.bluetooth != nullptr) {
    const bool ligado = m_svc.bluetooth->state().powered;
    pintarInterruptor(Bluetooth, ligado, ligado ? "bluetooth" : "bluetooth-off", ligado ? "ligado" : "desligado");
  }
  if (m_svc.notifications != nullptr) {
    const bool silencio = m_svc.notifications->doNotDisturb();
    pintarInterruptor(NaoPerturbe, silencio, silencio ? "bell-off" : "bell",
                      silencio ? "avisos em silêncio" : "desligado");
  }
  if (m_svc.nightLight != nullptr) {
    const bool ligada = m_svc.nightLight->enabled();
    pintarInterruptor(LuzNoturna, ligada, ligada ? "nightlight-on" : "nightlight-off",
                      !ligada ? "desligada" : (m_svc.nightLight->active() ? "ativa" : "agendada"));
  }
  m_sincronizando = false;
  refazerLista();

  // Pomodoro
  if (m_pomodoroDetalhe != nullptr && m_pomodoroBotao != nullptr) {
    const bool rodando = m_pomodoro.rodando();
    m_pomodoroDetalhe->setText(
        rodando ? "· faltam " + std::to_string(m_pomodoro.minutosRestantes()) + " min" : "· 25 min de foco"
    );
    m_pomodoroBotao->setText(rodando ? "Parar" : "Começar");
    m_pomodoroBotao->setCustomPalette(norvald::efeito::paletaBotao(!rodando));
  }

  // Cafeína: a tela não apaga nem suspende enquanto ligada
  if (m_cafeinaDetalhe != nullptr && m_cafeinaBotao != nullptr) {
    const bool ligada = m_svc.idleInhibitor != nullptr && m_svc.idleInhibitor->enabled();
    m_cafeinaDetalhe->setText(ligada ? "· a tela fica acesa" : "· a tela apaga sozinha");
    m_cafeinaBotao->setText(ligada ? "Desligar" : "Ligar");
    m_cafeinaBotao->setCustomPalette(norvald::efeito::paletaBotao(ligada));
  }

  // bateria: a conta do UPower (carga ÷ carga máxima de hoje), a mesma da barra
  if (m_svc.upower != nullptr && m_bateria != nullptr) {
    const UPowerState& b = m_svc.upower->state();
    if (!b.isPresent) {
      m_bateria->setText("sem bateria");
    } else {
      // enquanto o número sobe, quem escreve é a animação; depois dela, o valor de verdade
      if (!m_contando) {
        m_bateria->setText(porcento(b.percentage));
        desenharMedidorBateria(m_medidorBateria, m_escalaBateria, b.percentage);
      }
      if (m_iconeBateria != nullptr) {
        m_iconeBateria->setVisible(b.state == BatteryState::Charging);
      }
    }
  }
}

void NorvaldRapidoPanel::trocarSaida() {
  if (m_svc.audio == nullptr) {
    return;
  }
  // a próxima saída disponível, dando a volta
  const auto& saidas = m_svc.audio->state().sinks;
  std::vector<const AudioNode*> disponiveis;
  for (const auto& n : saidas) {
    if (n.available) {
      disponiveis.push_back(&n);
    }
  }
  if (disponiveis.size() < 2) {
    return;
  }
  const auto atual = m_svc.audio->state().defaultSinkId;
  auto it = std::ranges::find_if(disponiveis, [&](const AudioNode* n) { return n->id == atual; });
  const AudioNode* prox = (it == disponiveis.end() || std::next(it) == disponiveis.end()) ? disponiveis.front()
                                                                                          : *std::next(it);
  m_svc.audio->setDefaultSink(prox->id);
}

void NorvaldRapidoPanel::executar(const std::string& comando) {
  if (m_svc.ipc != nullptr) {
    (void)m_svc.ipc->execute(comando);
  }
}

void NorvaldRapidoPanel::abrirLista(Qual qual) {
  m_lista = m_lista == qual ? Total : qual;
  m_listaAssinatura.clear();
  // ao abrir, procura: redes por perto e aparelhos em modo de pareamento aparecem sozinhos
  if (m_lista == WiFi && m_svc.network != nullptr) {
    m_svc.network->requestScan();
  }
  PanelManager::instance().refreshPanel("rapido");
}

void NorvaldRapidoPanel::refazerLista() {
  if (m_listaFlex == nullptr) {
    return;
  }
  const float s = contentScale();
  struct Item {
    std::string nome;
    std::string sub;
    std::string glyph;
    std::string botao; // vazio = sem botão
    bool principal = false;
    std::function<void()> acao;
  };
  std::vector<Item> itens;
  std::string assinatura = std::to_string(static_cast<int>(m_lista));
  const auto depois = [] { PanelManager::instance().refreshPanel("rapido"); };

  if (m_lista == WiFi && m_svc.network != nullptr) {
    const auto& net = *m_svc.network;
    if (!net.state().wirelessEnabled) {
      itens.push_back({.nome = "Wi-Fi desligado", .sub = "toque no ícone para ligar", .glyph = "wifi-off"});
    } else {
      for (const auto& ap : norvald::redeLista(net)) {
        const bool salva = net.hasSavedConnection(ap.ssid);
        const bool precisaSenha = !ap.active && !salva && ap.requiresCredentials();
        Item it{.nome = ap.ssid,
                .sub = ap.active ? "conectada" : salva ? "salva" : precisaSenha ? "pede senha" : "aberta",
                .glyph = ap.secured ? "wifi" : "wifi"};
        if (ap.active) {
          it.botao = "Desconectar";
          it.acao = [this, depois] {
            if (m_svc.network != nullptr) m_svc.network->disconnect();
            depois();
          };
        } else if (precisaSenha) {
          // a senha se digita nas Configurações (o painel rápido não tem campo de texto)
          it.botao = "Senha…";
          it.acao = [this, ssid = ap.ssid] {
            norvald::RedeFormulario::pedirAlvo(ssid);  // abre no campo da rede certa
            PanelManager::instance().closePanelById("rapido");
            executar("panel-open central network");
          };
        } else {
          it.botao = "Conectar";
          it.principal = true;
          it.acao = [this, ap, depois] {
            if (m_svc.network != nullptr) (void)m_svc.network->activateAccessPoint(ap);
            depois();
          };
        }
        assinatura += "|" + ap.ssid + (ap.active ? "*" : "") + it.sub;
        itens.push_back(std::move(it));
      }
      if (itens.empty()) {
        itens.push_back({.nome = net.state().scanning ? "Procurando redes…" : "Nenhuma rede por perto", .glyph = "wifi"});
      }
    }
  } else if (m_lista == Bluetooth && m_svc.bluetooth != nullptr) {
    const auto& bt = *m_svc.bluetooth;
    if (!bt.state().powered) {
      itens.push_back({.nome = "Bluetooth desligado", .sub = "toque no ícone para ligar", .glyph = "bluetooth-off"});
    } else {
      for (const auto& d : norvald::bluetoothLista(bt.devices())) {
        Item it{.nome = d.alias, .sub = norvald::bluetoothSub(d), .glyph = "bluetooth"};
        const std::string caminho = d.path;
        if (!d.connecting) {
          it.botao = d.connected ? "Desconectar" : d.paired ? "Conectar" : "Parear";
          it.principal = !d.connected;
          const bool conectado = d.connected;
          const bool pareado = d.paired;
          it.acao = [this, caminho, conectado, pareado, depois] {
            if (m_svc.bluetooth != nullptr) {
              if (conectado) (void)m_svc.bluetooth->disconnectDevice(caminho);
              else if (pareado) (void)m_svc.bluetooth->connect(caminho);
              else (void)m_svc.bluetooth->pair(caminho);
            }
            depois();
          };
        }
        assinatura += "|" + d.alias + it.sub;
        itens.push_back(std::move(it));
      }
      if (itens.empty()) {
        itens.push_back({.nome = "Nenhum aparelho", .sub = "Mais opções › Procurar", .glyph = "bluetooth"});
      }
    }
  }

  if (assinatura == m_listaAssinatura) {
    return;
  }
  m_listaAssinatura = assinatura;
  m_listaFlex->clearChildren();
  m_listaFlex->setVisible(m_lista != Total);
  if (m_lista == Total) {
    return;
  }
  for (auto& it : itens) {
    auto l = ui::row({.align = FlexAlign::Center, .gap = e::e3 * s, .paddingV = e::e2 * s, .paddingH = e::e2 * s},
                     ui::glyph({.glyph = it.glyph, .glyphSize = e::iBotao * s, .color = e::tinta2()}));
    auto texto = ui::column({.align = FlexAlign::Start, .gap = 0.0F, .flexGrow = 1.0F},
                            ui::label({.text = it.nome, .fontSize = e::tCorpo * s, .color = e::tinta(), .maxLines = 1}));
    if (!it.sub.empty()) {
      texto->addChild(ui::label({.text = it.sub, .fontSize = e::tLegenda * s, .color = e::tinta3(), .maxLines = 1}));
    }
    l->addChild(std::move(texto));
    if (!it.botao.empty()) {
      auto alvo = std::make_shared<Button*>(nullptr); // o botão se conhece só depois de nascer
      auto b = ui::button({.text = it.botao, .fontSize = e::tLegenda * s,
                           .customPalette = norvald::efeito::paletaBotao(it.principal), .paddingV = e::e2 * s,
                           .paddingH = e::e3 * s, .radius = 10 * s,
                           .onClick = [this, acao = it.acao, principal = it.principal, alvo] {
                             if (principal) {
                               norvald::efeito::concluir(m_animations, *alvo); // cobre → verde-escuro ao concluir
                             }
                             if (acao) {
                               acao();
                             }
                           }});
      *alvo = b.get();
      norvald::efeito::prepararBotao([this] { return m_animations; }, *b);
      l->addChild(std::move(b));
    }
    m_listaFlex->addChild(std::move(l));
  }
  // rodapé: o resto (senha nova, esquecer rede, procurar aparelhos) fica nas Configurações
  const std::string secao = m_lista == WiFi ? "network" : "bluetooth";
  m_listaFlex->addChild(ui::button({.text = "Mais opções", .fontSize = e::tLegenda * s, .contentAlign = ButtonContentAlign::Start,
                                    .customPalette = norvald::paletas::icone(), .paddingV = e::e2 * s, .paddingH = e::e2 * s,
                                    .onClick = [this, secao] {
                                      PanelManager::instance().closePanelById("rapido");
                                      executar("panel-open central " + secao);
                                    }}));
}
