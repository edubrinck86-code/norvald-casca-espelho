#include "shell/dock/dock_espiada.h"

#include "compositors/compositor_platform.h"
#include "config/config_service.h"
#include "core/deferred_call.h"
#include "core/log.h"
#include "core/ui_phase.h"
#include "render/render_context.h"
#include "render/core/texture_manager.h"
#include "render/render_target.h"
#include "render/scene/input_area.h"
#include "render/scene/node.h"
#include "shell/dock/dock_espiada_recentes.h"
#include "shell/dock/dock_instance.h"
#include "shell/wayland/layer_surface.h"
#include "shell/dock/dock_model.h"
#include "shell/norvald/norvald_estilo.h"
#include "ui/controls/image.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/wayland/layer_shell.h"
#include "shell/wayland/wayland_toplevels.h"
#include "system/process.h"
#include "ui/builders.h"
#include "ui/controls/box.h"
#include "shell/tooltip/tooltip_manager.h"
#include "ui/controls/label.h"
#include "ui/popup_chrome.h"
#include "ui/style.h"
#include "wayland/popup_surface.h"
#include "wayland/wayland_connection.h"
#include "wayland/wayland_seat.h"
#include "xdg-shell-client-protocol.h"

#include <linux/input-event-codes.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

namespace shell::dock {
  namespace {

    constexpr Logger kLog("dock-espiada");
    namespace e = norvald::estilo;

    // 22/12 (ele: "pesa, nunca funciona 100%, naquele estilo windows ficasse mais leve"): lista, sem retrato de janela
    // nem miniatura de arquivo. Uma linha por janela (clicar foca, x fecha) e, embaixo, os recentes do app.
    // As linhas têm altura fixa (o popup nasce com o tamanho pronto); dentro delas quem arruma é o layout.
    constexpr float kCanto = e::raioPainel;
    constexpr float kRespiro = e::rBloco;
    constexpr float kAlturaTitulo = 28.0F;
    constexpr float kAlturaRotulo = 18.0F;
    constexpr float kLinhaA = 36.0F;
    constexpr float kLargura = 288.0F;
    constexpr std::size_t kMaxJanelas = 8;
    constexpr std::size_t kMaxRecentes = 5;
    constexpr std::int32_t kVaoDoIcone = 14; // folga entre o ícone e o painel (protótipo: bottom = 14 px)

    std::int64_t agoraMs() {
      return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
          .count();
    }

    struct Conteudo {
      std::string nome;
      std::string icone; // caminho do ícone do app (o mesmo do dock)
      std::string ativa; // identificador da janela em foco
      std::vector<ToplevelInfo> janelas;
      std::vector<RecenteEspiada> recentes;
      std::string rotuloRecentes;
    };

    float alturaDoConteudo(const Conteudo& c) {
      const float linhas = static_cast<float>(std::max<std::size_t>(1, c.janelas.size()) + c.recentes.size());
      float h = kAlturaTitulo + e::rGrupo + linhas * kLinhaA;
      if (!c.recentes.empty()) h += 2.0F * e::rGrupo + kAlturaRotulo;
      return h;
    }

    std::string nomeDoApp(const DockItemAction& a) {
      const auto& en = a.entry;
      return !en.name.empty() ? en.name : !en.genericName.empty() ? en.genericName : en.id;
    }

    popup_chrome::Attachment anexoParaBorda(DockEdge edge) {
      using H = popup_chrome::HorizontalAttachment;
      using V = popup_chrome::VerticalAttachment;
      switch (edge) {
      case DockEdge::Bottom:
        return {.horizontal = H::Center, .vertical = V::Bottom};
      case DockEdge::Top:
        return {.horizontal = H::Center, .vertical = V::Top};
      case DockEdge::Right:
        return {.horizontal = H::Right, .vertical = V::Center};
      case DockEdge::Left:
        break;
      }
      return {.horizontal = H::Left, .vertical = V::Center};
    }

  } // namespace

  DockEspiada::DockEspiada(CompositorPlatform& platform, ConfigService& config, RenderContext& renderContext)
      : m_platform(platform), m_config(config), m_renderContext(renderContext) {}

  DockEspiada::~DockEspiada() { fechar(); }

  void DockEspiada::reagendar() {
    const auto prazo = m_tempos.proximoPrazoMs();
    if (!prazo.has_value()) {
      m_timer.stop();
      return;
    }
    const auto espera = std::max<std::int64_t>(1, *prazo - agoraMs());
    m_timer.start(std::chrono::milliseconds(espera), [this] { aoTimer(); });
  }

  void DockEspiada::aoTimer() {
    const auto acao = m_tempos.avancar(agoraMs());
    switch (acao.tipo) {
    case EspiadaTempos::AcaoTipo::Abrir:
      abrir();
      break;
    case EspiadaTempos::AcaoTipo::Fechar:
      // O relógio já se zerou; só derruba o painel.
      m_popup.reset();
      if (m_donoBalao != nullptr) {
        silenciarBalao(*m_donoBalao, false);
      }
      break;
    case EspiadaTempos::AcaoTipo::Nada:
      break;
    }
    reagendar();
  }

  void DockEspiada::itemEntrou(DockInstance& instance, const DockItemAction& action, std::size_t indice) {
    m_dono = &instance;
    m_indice = indice;
    m_acao = action;
    const bool semJanela = windowsForDockItem(
                               m_platform, action.windowLookupIdLower, action.windowLookupWmClassLower,
                               dockFilterOutput(instance.config, instance.output)
    ).empty();
    if (semJanela && m_tempos.cedeParaItemSemJanela(static_cast<int>(indice))) {
      m_popup.reset();
      devolverNome();
    }
    m_tempos.ponteiroEntrouNoItem(static_cast<int>(indice), agoraMs());
    reagendar();
  }

  void DockEspiada::itemMoveu() {
    m_tempos.ponteiroMoveuNoItem(agoraMs());
    reagendar();
  }

  void DockEspiada::itemSaiu() {
    m_tempos.ponteiroSaiuDoItem(agoraMs());
    reagendar();
  }

  void DockEspiada::clicou() {
    m_tempos.clicou();
    fechar();
  }

  void DockEspiada::fechar() {
    m_timer.stop();
    m_tempos.clicou(); // zera o relógio: nada pendente, nada aberto
    m_popup.reset();
    if (m_donoBalao != nullptr) {
      silenciarBalao(*m_donoBalao, false);
    }
  }

  void DockEspiada::instanciaSaiu(const DockInstance& instance) {
    if (m_dono == &instance || m_donoBalao == &instance) {
      fechar();
      m_dono = nullptr;
      m_donoBalao = nullptr;
    }
  }

  void DockEspiada::silenciarBalao(DockInstance& instance, bool silenciar) {
    // O balão de nome some enquanto a espiada está aberta: o painel já diz o nome em Caslon.
    for (auto& item : instance.items) {
      if (item.area != nullptr) {
        item.area->setTooltip(silenciar ? std::string{} : item.tooltipText);
      }
    }
    m_donoBalao = silenciar ? &instance : nullptr;
  }

  void DockEspiada::devolverNome() {
    if (m_donoBalao == nullptr) {
      return;
    }
    silenciarBalao(*m_donoBalao, false);
    if (m_dono == nullptr || m_dono->surface == nullptr || m_indice >= m_dono->items.size()) {
      return;
    }
    // O mouse já tinha entrado no ícone com o nome calado: sem repetir o aviso, o balão não nasce.
    TooltipManager::instance().onHoverChange(
        m_dono->items[m_indice].area, m_dono->surface->layerSurface(), m_dono->output
    );
  }

  bool DockEspiada::aoEventoDoPonteiro(const PointerEvent& event) {
    if (m_popup == nullptr) {
      return false;
    }
    const bool estavaDentro = m_popup->pointerInside;
    const bool consumido = routePopupEvent(*m_popup, event);
    if (m_popup != nullptr && m_popup->pointerInside != estavaDentro) {
      if (m_popup->pointerInside) {
        m_tempos.ponteiroEntrouNoPainel();
      } else {
        m_tempos.ponteiroSaiuDoPainel(agoraMs());
      }
      reagendar();
    }
    return consumido;
  }

  void DockEspiada::abrir() {
    m_popup.reset();
    if (m_dono == nullptr || !m_platform.hasXdgShell() || m_indice >= m_dono->items.size()) {
      m_tempos.clicou();
      return;
    }
    DockInstance& instance = *m_dono;
    InputArea* const areaDoIcone = instance.items[m_indice].area;
    if (areaDoIcone == nullptr || instance.surface == nullptr) {
      m_tempos.clicou();
      return;
    }

    auto conteudo = std::make_shared<Conteudo>();
    conteudo->nome = nomeDoApp(m_acao);
    if (Image* img = instance.items[m_indice].iconImage; img != nullptr) conteudo->icone = img->sourcePath();
    if (const auto ativa = m_platform.activeToplevel(); ativa.has_value()) conteudo->ativa = ativa->identifier;
    conteudo->janelas = windowsForDockItem(
        m_platform, m_acao.windowLookupIdLower, m_acao.windowLookupWmClassLower,
        dockFilterOutput(instance.config, instance.output)
    );
    // 22/12 (ele): app fechado não espia — fica só o balão com o nome; a espiada é das janelas abertas
    if (conteudo->janelas.empty()) {
      m_tempos.clicou();
      devolverNome();
      return;
    }
    if (conteudo->janelas.size() > kMaxJanelas) {
      conteudo->janelas.resize(kMaxJanelas);
    }
    FiltroRecentes filtro = FiltroRecentes::Tudo;
    if (appTemRecentes(m_acao.windowLookupIdLower.empty() ? m_acao.idLower : m_acao.windowLookupIdLower, filtro)
        || appTemRecentes(m_acao.idLower, filtro)) {
      conteudo->recentes = carregarRecentes(filtro, kMaxRecentes);
      conteudo->rotuloRecentes = "Recentes";
    }

    const float alturaConteudo = alturaDoConteudo(*conteudo) + 2.0F * kRespiro;
    const float larguraConteudo = kLargura + 2.0F * kRespiro;
    const auto chrome = popup_chrome::computeGeometry(
        larguraConteudo, alturaConteudo, m_config.config().shell.shadow, Style::popupShadowsEnabled()
    );

    // Âncora: a célula do ícone (o painel nasce da peça tocada, centrado nela).
    float ax = 0.0F;
    float ay = 0.0F;
    Node::absolutePosition(areaDoIcone, ax, ay);
    const auto aw = std::max(1, static_cast<std::int32_t>(std::round(areaDoIcone->width())));
    const auto ah = std::max(1, static_cast<std::int32_t>(std::round(areaDoIcone->height())));

    const DockEdge edge = instance.config.position;
    PopupSurfaceConfig cfg{
        .anchorX = static_cast<std::int32_t>(std::round(ax)),
        .anchorY = static_cast<std::int32_t>(std::round(ay)),
        .anchorWidth = aw,
        .anchorHeight = ah,
        .width = chrome.surfaceWidth,
        .height = chrome.surfaceHeight,
        .constraintAdjustment = XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_SLIDE_X
            | XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_SLIDE_Y,
        .serial = m_platform.lastInputSerial(),
        .grab = false, // espiar não toma o teclado nem o ponteiro: o dock continua vivo por baixo
    };
    switch (edge) {
    case DockEdge::Bottom:
      cfg.anchor = XDG_POSITIONER_ANCHOR_TOP;
      cfg.gravity = XDG_POSITIONER_GRAVITY_TOP;
      cfg.offsetY = -kVaoDoIcone;
      break;
    case DockEdge::Top:
      cfg.anchor = XDG_POSITIONER_ANCHOR_BOTTOM;
      cfg.gravity = XDG_POSITIONER_GRAVITY_BOTTOM;
      cfg.offsetY = kVaoDoIcone;
      break;
    case DockEdge::Right:
      cfg.anchor = XDG_POSITIONER_ANCHOR_LEFT;
      cfg.gravity = XDG_POSITIONER_GRAVITY_LEFT;
      cfg.offsetX = -kVaoDoIcone;
      break;
    case DockEdge::Left:
      cfg.anchor = XDG_POSITIONER_ANCHOR_RIGHT;
      cfg.gravity = XDG_POSITIONER_GRAVITY_RIGHT;
      cfg.offsetX = kVaoDoIcone;
      break;
    }
    popup_chrome::applyToConfig(cfg, chrome, anexoParaBorda(edge));

    auto popup = std::make_unique<DockPopup>();
    popup->surface = std::make_unique<PopupSurface>(m_platform.wayland());
    popup->surface->setRenderContext(&m_renderContext);
    popup->chrome = chrome;
    popup->windows = conteudo->janelas;
    DockPopup* const p = popup.get();

    p->surface->setConfigureCallback([p](std::uint32_t, std::uint32_t) { p->surface->requestLayout(); });
    p->surface->setPrepareFrameCallback([this, p, conteudo](bool, bool needsLayout) {
      if (p->surface == nullptr) {
        return;
      }
      const auto w = p->surface->width();
      const auto h = p->surface->height();
      if (w == 0 || h == 0) {
        return;
      }
      m_renderContext.makeCurrent(p->surface->renderTarget());
      const bool precisaCena = p->sceneRoot == nullptr
          || static_cast<std::uint32_t>(std::round(p->sceneRoot->width())) != w
          || static_cast<std::uint32_t>(std::round(p->sceneRoot->height())) != h;
      if (!precisaCena && !needsLayout) {
        return;
      }
      UiPhaseScope fase(UiPhase::Layout);

      p->sceneRoot = ui::node({});
      p->sceneRoot->setSize(static_cast<float>(w), static_cast<float>(h));
      if (Style::popupShadowsEnabled()) {
        popup_chrome::addShadow(*p->sceneRoot, p->chrome, m_config.config().shell.shadow, kCanto);
      }

      // O vidro da casca; o desfoque atrás do popup vem da regra [blur] do Wayfire (type "unmanaged").
      const float cx = p->chrome.contentX();
      const float cy = p->chrome.contentY();
      auto corpo = ui::node({.x = cx, .y = cy, .width = p->chrome.contentWidth, .height = p->chrome.contentHeight});
      corpo->addChild(ui::box({
          .fill = e::vidroJanela(),
          .border = e::aro(),
          .borderWidth = 1.0F,
          .radius = kCanto,
          .width = p->chrome.contentWidth,
          .height = p->chrome.contentHeight,
      }));

      const float largura = p->chrome.contentWidth - 2.0F * kRespiro;
      Renderer& renderer = p->surface->renderTarget().renderer();
      auto pilha = ui::column({.align = FlexAlign::Stretch, .gap = e::rGrupo, .width = largura});
      pilha->setPosition(kRespiro, kRespiro);
      // cabeçalho: nome em Caslon à esquerda, quantas janelas à direita
      auto cab = ui::row({.align = FlexAlign::Center, .gap = e::rBloco, .paddingH = e::rGrupo, .width = largura, .height = kAlturaTitulo});
      cab->addChild(ui::label({
          .text = conteudo->nome,
          .fontSize = e::tTitulo,
          .fontFamily = std::string(e::fonteSerifa),
          .color = e::tinta(),
          .maxLines = 1,
          .ellipsize = TextEllipsize::End,
          .flexGrow = 1.0F,
      }));
      if (!conteudo->janelas.empty()) {
        const auto n = conteudo->janelas.size();
        cab->addChild(ui::label({
            .text = std::to_string(n) + (n == 1 ? " janela" : " janelas"),
            .fontSize = e::tLegenda,
            .color = e::tinta2(),
        }));
      }
      pilha->addChild(std::move(cab));

      auto fecharDepois = [this] { DeferredCall::callLater([this] { fechar(); }); };

      // uma linha: ícone, texto e (nas janelas) o x; acende inteira sob o ponteiro
      const auto linha = [largura](std::unique_ptr<Node> icone, const std::string& texto, bool destaque,
                                   std::unique_ptr<Node> fim, std::function<void()> aoClicar) {
        Box* fundo = nullptr;
        auto area = ui::inputArea({
            .width = largura,
            .height = kLinhaA,
            .onClick = [aoClicar = std::move(aoClicar)](const InputArea::PointerData& d) {
              if (d.button == BTN_LEFT) aoClicar();
            },
        });
        area->setAcceptedButtons(InputArea::buttonMask({BTN_LEFT}));
        const ColorSpec normal = destaque ? e::cartao() : e::transparente();
        area->addChild(ui::box({.out = &fundo, .fill = normal, .radius = e::raioControle, .width = largura,
                                .height = kLinhaA}));
        auto fila = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo, .paddingH = e::rGrupo, .width = largura,
                             .height = kLinhaA});
        fila->addChild(std::move(icone));
        fila->addChild(ui::label({
            .text = texto,
            .fontSize = e::tCorpo,
            .color = destaque ? e::tinta() : e::tinta2(),
            .maxLines = 1,
            .ellipsize = TextEllipsize::Middle,
            .flexGrow = 1.0F,
        }));
        if (fim != nullptr) fila->addChild(std::move(fim));
        area->addChild(std::move(fila));
        area->setOnEnter([fundo](const InputArea::PointerData&) { fundo->setFill(e::cartaoHover()); });
        area->setOnLeave([fundo, normal] { fundo->setFill(normal); });
        return area;
      };

      auto janelas = ui::column({.align = FlexAlign::Stretch, .width = largura});
      if (conteudo->janelas.empty()) {
        auto vazio = ui::row({.align = FlexAlign::Center, .paddingH = e::rGrupo, .width = largura, .height = kLinhaA});
        vazio->addChild(ui::label({.text = "Nenhuma janela aberta · clique para abrir", .fontSize = e::tCorpo,
                                   .color = e::tinta2(), .maxLines = 1}));
        janelas->addChild(std::move(vazio));
      }
      for (const auto& jan : conteudo->janelas) {
        std::unique_ptr<Node> icone;
        if (conteudo->icone.empty()) {
          icone = ui::glyph({.glyph = "app-window", .glyphSize = e::iLista, .color = e::tinta2()});
        } else {
          icone = ui::image({.fit = ImageFit::Contain, .width = e::iLista, .height = e::iLista,
                             .configure = [&renderer, caminho = conteudo->icone](Image& img) {
                               img.setSourceFile(renderer, caminho);
                             }});
        }
        auto x = ui::button({.glyph = "x", .glyphSize = e::iTexto, .customPalette = norvald::paletas::icone(),
                             .radius = e::rGrupo, .width = 24.0F, .height = 24.0F,
                             .onClick = [this, jan, fecharDepois] {
                               m_platform.closeToplevelInfo(jan);
                               fecharDepois();
                             }});
        janelas->addChild(linha(std::move(icone), jan.title.empty() ? conteudo->nome : jan.title,
                                !conteudo->ativa.empty() && jan.identifier == conteudo->ativa, std::move(x),
                                [this, jan, fecharDepois] {
                                  m_platform.activateToplevelInfo(jan);
                                  fecharDepois();
                                }));
      }
      pilha->addChild(std::move(janelas));

      if (!conteudo->recentes.empty()) {
        auto rotulo = ui::row({.align = FlexAlign::Center, .paddingH = e::rGrupo, .width = largura,
                               .height = kAlturaRotulo});
        rotulo->addChild(ui::label({.text = conteudo->rotuloRecentes, .fontSize = e::tLegenda, .color = e::tinta3()}));
        pilha->addChild(std::move(rotulo));
        auto lista = ui::column({.align = FlexAlign::Stretch, .width = largura});
        for (const auto& rec : conteudo->recentes) {
          std::error_code ec;
          const bool pasta = std::filesystem::is_directory(rec.caminho, ec);
          lista->addChild(linha(
              ui::glyph({.glyph = pasta ? "folder" : "file-text", .glyphSize = e::iLista, .color = e::cobre()}),
              rec.nome, false, nullptr, [caminho = rec.caminho, fecharDepois] {
                (void)process::runAsync(std::vector<std::string>{"xdg-open", caminho});
                fecharDepois();
              }));
        }
        pilha->addChild(std::move(lista));
      }

      corpo->addChild(std::move(pilha));
      p->sceneRoot->addChild(std::move(corpo));
      // sem esta passada os rótulos e as fichas ficavam sem medida: texto subia, a sigla ia para a esquerda (22/12)
      p->sceneRoot->layout(renderer);
      p->inputDispatcher.setSceneRoot(p->sceneRoot.get());
      p->inputDispatcher.setCursorShapeCallback([this](std::uint32_t serial, std::uint32_t shape) {
        m_platform.setCursorShape(serial, shape);
      });
      p->surface->setSceneRoot(p->sceneRoot.get());
    });
    p->surface->setDismissedCallback([this] { DeferredCall::callLater([this] { fechar(); }); });

    auto* const camadaPai = m_platform.layerSurfaceFor(instance.surface->wlSurface());
    if (camadaPai == nullptr || !p->surface->initialize(LayerShell::popupAttach(camadaPai), instance.output, cfg)) {
      kLog.warn("dock: não consegui criar a espiada do ícone");
      m_tempos.clicou();
      return;
    }
    popup_chrome::setContentInputRegion(*p->surface, p->chrome);
    p->wlSurface = p->surface->wlSurface();
    m_popup = std::move(popup);

    dismissDockTooltip();
    silenciarBalao(instance, true);
  }

} // namespace shell::dock
