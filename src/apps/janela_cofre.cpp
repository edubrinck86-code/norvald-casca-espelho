#include "apps/janela_cofre.h"

#include "apps/tela_app.h"
#include "config/config_service.h"
#include "core/deferred_call.h"
#include "core/input/key_modifiers.h"
#include "core/input/key_symbols.h"
#include "core/log.h"
#include "render/render_context.h"
#include "render/scene/input_area.h"
#include "shell/norvald/central_estilo.h"
#include "shell/norvald/central_pagina_contas.h"
#include "shell/norvald/janela_padrao.h"
#include "shell/norvald/norvald_estilo.h"
#include "ui/builders.h"
#include "wayland/wayland_seat.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <linux/input-event-codes.h>
#include <xkbcommon/xkbcommon-keysyms.h>

namespace e = norvald::estilo;

namespace norvald::apps {

  namespace {
    constexpr Logger kLog("cofre");
    constexpr float kLargura = 820.0F;
    constexpr float kAltura = 640.0F;
    // acima disto a linha de ajuste fica comprida demais entre o nome e o botão
    constexpr float kLarguraPagina = 760.0F;

    struct Aba {
      const char* id;
      const char* nome;
    };
    constexpr std::array kAbas{Aba{"chave", "Chaves de API"}, Aba{"senha", "Senhas"},   Aba{"app", "Apps"},
                               Aba{"historico", "Histórico"}, Aba{"contas", "Contas"}, Aba{"sistema", "Do sistema"}};
  } // namespace

  JanelaCofre::JanelaCofre(ConfigService& config, ContasOnline& contas) : m_config(config), m_servicoContas(contas) {}

  JanelaCofre::~JanelaCofre() {
    *m_vivo = false;
    m_superficie.reset();
    destruir();
  }

  float JanelaCofre::escala() const { return std::max(0.1F, m_config.config().accessibility.uiScale); }

  void JanelaCofre::ligarTela(TelaApp& tela) {
    m_tela = &tela;
    const auto depois = [this] {
      // o clique reconstrói a página: roda depois do evento, nunca dentro dele
      DeferredCall::callLater([this, vivo = std::weak_ptr<bool>(m_vivo)] {
        if (const auto v = vivo.lock(); v && *v) {
          refazer();
        }
      });
    };
    const CofreTelaGanchos ganchos{
        .refazer = depois,
        .arrumar = [this] { if (aberta()) m_superficie->requestLayout(); },
        .focar = [this](InputArea* area) { if (aberta()) m_entrada.setFocus(area); },
    };
    const CofreCopiaGanchos copia{
        .copiar = [this](std::string t) { return m_tela->copia.copySensitiveText(std::move(t)); },
        .textoCopiado = [this] { return m_tela->copia.clipboardText(); },
        .limparCopia = [this] { m_tela->copia.clearSelection(); },
    };
    m_chaves.ligar(ganchos, copia);
    m_sistema.ligar(ganchos, copia);
  }

  void JanelaCofre::lerContas() {
    m_servicoContas.listar([this, vivo = std::weak_ptr<bool>(m_vivo)](bool ok, std::vector<ContaOnline> lidas) {
      if (const auto v = vivo.lock(); !v || !*v) {
        return;
      }
      m_contas = ok ? std::move(lidas) : std::vector<ContaOnline>{};
      m_contasProntas = true;
      if (m_aba == "contas") {
        refazer();
      }
    });
  }

  void JanelaCofre::abrir(const std::string& aba) {
    if (m_tela == nullptr || !m_tela->wayland.hasXdgShell()) {
      return;
    }
    if (std::ranges::any_of(kAbas, [&](const Aba& a) { return aba == a.id; })) {
      irPara(aba);
    }
    lerContas();
    if (aberta()) {
      refazer(); // um pedido novo pode estar esperando a senha
      return;
    }
    m_superficie = std::make_unique<ToplevelSurface>(m_tela->wayland);
    m_superficie->setRenderContext(&m_tela->render);
    m_superficie->setAnimationManager(&m_animacoes);
    m_superficie->setClosedCallback([this] {
      destruir();
      m_superficie.reset();
    });
    m_superficie->setConfigureCallback([this](std::uint32_t, std::uint32_t) {
      if (m_superficie != nullptr) {
        m_superficie->requestLayout();
      }
    });
    m_superficie->setPrepareFrameCallback([this](bool, bool) { desenhar(); });
    m_superficie->setUpdateCallback([] {});
    const float s = escala();
    const ToplevelSurfaceConfig cfg{
        .width = static_cast<std::uint32_t>(std::round(kLargura * s)),
        .height = static_cast<std::uint32_t>(std::round(kAltura * s)),
        .minWidth = static_cast<std::uint32_t>(std::round(janela::kLarguraMinima * s)),
        .minHeight = static_cast<std::uint32_t>(std::round(420 * s)),
        .title = "Cofre",
        .appId = "norvald-cofre",
        .ownTitleBar = true,
    };
    if (!m_superficie->initialize(m_tela->wayland.lastPointerOutput(), cfg)) {
      kLog.warn("não deu para criar a janela");
      m_superficie.reset();
      return;
    }
    m_ponteiroDentro = false;
  }

  void JanelaCofre::fechar() {
    if (m_superficie != nullptr) {
      m_superficie->close();
    }
  }

  void JanelaCofre::destruir() {
    // some com o que estava à vista e esquece a confirmação
    m_chaves.fechar();
    m_sistema.fechar();
    m_entrada.setSceneRoot(nullptr);
    if (m_superficie != nullptr) {
      m_superficie->setSceneRoot(nullptr);
    }
    m_animacoes.cancelAll();
    m_raiz = m_abas = m_pagina = nullptr;
    m_cena.reset();
    m_sujo = true;
  }

  void JanelaCofre::irPara(const std::string& aba) {
    if (m_aba == aba) {
      return;
    }
    m_aba = aba;
    m_rolagem.offset = 0.0F;
    m_chaves.recolher();
    m_sistema.fechar();
    refazer();
  }

  void JanelaCofre::repintar() {
    if (aberta()) {
      m_superficie->requestRedraw();
    }
  }

  void JanelaCofre::refazer() {
    m_sujo = true;
    if (aberta()) {
      m_superficie->requestLayout();
    }
  }

  void JanelaCofre::largarFoco(const Node* dentroDe) {
    for (const Node* n = m_entrada.focusedArea(); n != nullptr; n = n->parent()) {
      if (n == dentroDe) {
        m_entrada.setFocus(nullptr);
        return;
      }
    }
  }

  void JanelaCofre::preencher() {
    m_sujo = false;
    const float s = escala();
    largarFoco(m_raiz);
    m_abas->clearChildren();
    for (const Aba& a : kAbas) {
      m_abas->addChild(ui::button({.text = a.nome, .fontSize = e::tCorpo * s, .selected = m_aba == a.id,
                                   .customPalette = central::navegacao(), .paddingV = e::rGrupo * s,
                                   .paddingH = e::rBloco * s, .radius = 999.0F, .onClick = [this, id = a.id] {
                                     DeferredCall::callLater([this, id, vivo = std::weak_ptr<bool>(m_vivo)] {
                                       if (!vivo.expired()) irPara(id);
                                     });
                                   }}));
    }
    m_pagina->clearChildren();
    if (m_aba == "sistema") {
      m_sistema.preencher(*m_pagina, s);
      return;
    }
    if (m_aba != "contas") {
      m_chaves.preencher(*m_pagina, m_aba, s);
      return;
    }
    contasPaginaPreencher(*m_pagina, {
        .servico = &m_servicoContas,
        .contas = &m_contas,
        .prontas = m_contasProntas,
        .estado = &m_contasEstado,
        .escala = s,
        .refazer = [this] { DeferredCall::callLater([this, v = std::weak_ptr<bool>(m_vivo)] { if (!v.expired()) refazer(); }); },
        .reler = [this] { lerContas(); },
        .saiu = {},
    });
    auto aviso = central::cartao(s);
    aviso->addChild(central::linha("O motor nunca lê o Google Drive",
                                   "Agenda e Tarefas usam a conta; os documentos ficam no disco", s));
    m_pagina->addChild(std::move(aviso));
  }

  void JanelaCofre::montar(float largura, float altura) {
    const float s = escala();
    m_cena = ui::node({});
    m_cena->setAnimationManager(&m_animacoes);
    m_cena->addChild(ui::box({.width = largura, .height = altura, .configure = [s](Box& b) { janela::fundo(b, s); }}));

    auto raiz = ui::column({.out = &m_raiz, .align = FlexAlign::Stretch, .gap = 0.0F});
    auto barra = ui::row({.align = FlexAlign::Center, .gap = e::rColado * s, .paddingH = janela::kRespiroBarra * s,
                          .height = janela::kAlturaBarra * s});
    barra->addChild(ui::label({.text = "Cofre", .fontSize = e::tTitulo * s, .fontFamily = e::fonteSerifa,
                               .color = e::tinta()}));
    barra->addChild(ui::row({.height = 1.0F, .flexGrow = 1.0F}));
    barra->addChild(janela::botoes({
        .appId = "norvald-cofre",
        .minimizar = [this] { if (m_superficie) m_superficie->minimize(); },
        .maximizar = [this] { if (m_superficie) m_superficie->toggleMaximized(); },
        .fechar = [this] { fechar(); },
    }, s));
    raiz->addChild(std::move(barra));
    raiz->addChild(ui::separator({.color = e::linha(), .thickness = 1.0F, .spacing = 0.0F}));
    raiz->addChild(ui::row({.out = &m_abas, .align = FlexAlign::Center, .gap = e::rColado * s,
                            .paddingV = e::rBloco * s, .paddingH = e::rCartao * s}));
    auto rola = ui::scrollView({.state = &m_rolagem, .viewportPaddingH = e::rCartao * s,
                                .viewportPaddingV = 0.0F, .flexGrow = 1.0F});
    m_pagina = rola->content();
    m_pagina->setAlign(FlexAlign::Stretch);
    m_pagina->setGap(e::rBloco * s);
    m_pagina->setPadding(0.0F, 0.0F, e::rCartao * s, 0.0F);
    raiz->addChild(std::move(rola));
    m_cena->addChild(std::move(raiz));

    m_entrada.setTextInputContext(m_superficie->wlSurface(), m_tela->wayland.textInputService());
    m_entrada.setCursorShapeCallback([this](std::uint32_t serial, std::uint32_t forma) {
      m_tela->wayland.setCursorShape(serial, forma);
    });
    m_entrada.setSceneRoot(m_cena.get());
    m_superficie->setSceneRoot(m_cena.get());
    m_sujo = true;
  }

  void JanelaCofre::desenhar() {
    if (m_superficie == nullptr) {
      return;
    }
    const auto largura = static_cast<float>(m_superficie->width());
    const auto altura = static_cast<float>(m_superficie->height());
    if (largura <= 0 || altura <= 0) {
      return;
    }
    m_tela->render.makeCurrent(m_superficie->renderTarget());
    if (m_cena == nullptr) {
      montar(largura, altura);
    }
    m_cena->setSize(largura, altura);
    m_cena->children().front()->setSize(largura, altura); // o vidro
    m_raiz->setSize(largura, altura);
    if (m_sujo) {
      preencher();
    }
    // janela larga: a página fica no meio, sem esticar as linhas
    const float sobra = std::max(0.0F, (largura - kLarguraPagina * escala()) / 2 - e::rCartao * escala());
    m_pagina->setPadding(0.0F, sobra, e::rCartao * escala(), sobra);
    m_raiz->layout(m_superficie->renderTarget().renderer());
  }

  void JanelaCofre::pintar() {
    if (m_superficie == nullptr || m_cena == nullptr) {
      return;
    }
    if (m_cena->layoutDirty()) {
      m_superficie->requestLayout();
    } else if (m_cena->paintDirty()) {
      m_superficie->requestRedraw();
    }
  }

  bool JanelaCofre::ponteiro(const PointerEvent& ev) {
    if (!aberta()) {
      return false;
    }
    const bool nesta = ev.surface != nullptr && ev.surface == m_superficie->wlSurface();
    if (!nesta && !m_ponteiroDentro) {
      return false;
    }
    const auto x = static_cast<float>(ev.sx);
    const auto y = static_cast<float>(ev.sy);
    if (nesta && m_bordas.tratar(ev, *m_superficie, m_entrada, m_tela->wayland, escala())) {
      pintar();
      return true;
    }
    switch (ev.type) {
    case PointerEvent::Type::Enter:
      m_ponteiroDentro = true;
      m_entrada.pointerEnter(x, y, ev.serial);
      break;
    case PointerEvent::Type::Leave:
      m_ponteiroDentro = false;
      m_entrada.pointerLeave();
      break;
    case PointerEvent::Type::Motion:
      m_entrada.pointerMotion(x, y, m_tela->wayland.lastInputSerial());
      break;
    case PointerEvent::Type::Button:
      m_entrada.pointerMotion(x, y, ev.serial);
      if (ev.pressed && ev.button == BTN_LEFT && m_entrada.hoveredArea() == nullptr
          && y < janela::kAlturaBarra * escala()) {
        m_bordas.pegarBarra(ev, *m_superficie);
        return true;
      }
      m_entrada.pointerButton(x, y, ev.button, ev.pressed, ev.serial, ev.time, ev.touch);
      break;
    case PointerEvent::Type::Axis:
      m_entrada.pointerAxis(x, y, ev.axis, ev.axisSource, ev.axisValue, ev.axisDiscrete, ev.axisValue120,
                            ev.axisLines);
      break;
    }
    pintar();
    return true;
  }

  void JanelaCofre::tecla(const KeyboardEvent& ev) {
    if (!aberta()) {
      return;
    }
    const bool ctrl = (ev.modifiers & KeyMod::Ctrl) != 0;
    if (ev.pressed && ctrl && (ev.sym == XKB_KEY_w || ev.sym == XKB_KEY_W)) {
      fechar();
      return;
    }
    if (ev.pressed && KeySymbol::isEscape(ev.sym)) {
      if (m_entrada.focusedArea() == nullptr) {
        fechar();
        return;
      }
      m_entrada.setFocus(nullptr); // no campo, o primeiro Esc só solta o texto
      pintar();
      return;
    }
    m_entrada.keyEvent(ev.sym, ev.utf32, ev.modifiers, ev.pressed, ev.preedit);
    pintar();
  }

} // namespace norvald::apps
