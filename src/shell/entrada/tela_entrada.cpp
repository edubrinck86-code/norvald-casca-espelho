#include "shell/entrada/tela_entrada.h"

#include "core/ui_phase.h"
#include "render/core/renderer.h"
#include "render/render_context.h"
#include "shell/lockscreen/lockscreen_chuva_node.h"
#include "shell/norvald/botao_cobre.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "ui/builders.h"
#include "ui/controls/button.h"
#include "ui/controls/flex.h"
#include "ui/controls/image.h"
#include "ui/controls/label.h"
#include "wayland/wayland_connection.h"

#include <algorithm>

namespace norvald::entrada {

  namespace {
    namespace e = norvald::estilo;
    constexpr float kLarguraCartao = e::larguraRapido; // 380, a mesma do painel rápido
    constexpr float kLarguraDentro = kLarguraCartao - 2.0F * e::rCartao;
    constexpr std::size_t kMaisPontos = 28; // mais que isso não diz nada e estoura o campo

    std::string pontos(std::size_t n) {
      std::string s;
      for (std::size_t i = 0; i < std::min(n, kMaisPontos); ++i) {
        s += "•";
      }
      return s;
    }
  } // namespace

  TelaEntrada::TelaEntrada(
      WaylandConnection& wayland, RenderContext& render, wl_output* saida, AcoesTela acoes, std::string fundo
  )
      : m_wayland(wayland), m_render(render), m_saida(saida), m_acoes(std::move(acoes)), m_fundo(std::move(fundo)) {}

  TelaEntrada::~TelaEntrada() {
    m_relogio.desligarTimer();
    m_entrada.setSceneRoot(nullptr);
    m_superficie.reset();
  }

  bool TelaEntrada::abrir() {
    LayerSurfaceConfig cfg{
        .nameSpace = "norvald_entrada",
        .layer = LayerShellLayer::Overlay,
        .anchor = LayerShellAnchor::Top | LayerShellAnchor::Bottom | LayerShellAnchor::Left | LayerShellAnchor::Right,
        .exclusiveZone = -1,
        .keyboard = LayerShellKeyboard::Exclusive,
    };
    m_superficie = std::make_unique<LayerSurface>(m_wayland, cfg);
    if (!m_superficie->initialize(m_saida)) {
      return false;
    }
    montar();
    m_entrada.setSceneRoot(&m_raiz);
    m_entrada.setCursorShapeCallback([this](std::uint32_t serial, std::uint32_t forma) {
      m_wayland.setCursorShape(serial, forma);
    });
    m_superficie->setAnimationManager(&m_animacoes);
    m_superficie->setPrepareFrameCallback([this](bool, bool) { arrumar(); });
    m_superficie->setRenderContext(&m_render);
    m_superficie->setSceneRoot(&m_raiz);
    m_superficie->requestLayout();
    m_relogio.ligarTimer([this] { m_superficie->requestLayout(); });
    return true;
  }

  void TelaEntrada::montar() {
    m_raiz.addChild(ui::box({.fill = colorSpecFromRole(ColorRole::Surface), .configure = [](Box& b) {
                               b.setZIndex(-3);
                             }}));
    if (!m_fundo.empty()) {
      auto imagem = std::make_unique<Image>();
      imagem->setFit(ImageFit::Cover);
      imagem->setZIndex(-2);
      m_imagem = imagem.get();
      m_raiz.addChild(std::move(imagem));
    }
    // o mesmo véu do bloqueio, para o texto ler sobre qualquer papel de parede
    m_raiz.addChild(ui::box({.out = &m_veu, .fill = colorSpecFromRole(ColorRole::Shadow, 0.55F), .configure = [](Box& b) {
                               b.setZIndex(-1);
                             }}));
    auto chuva = std::make_unique<lockscreen::LockscreenChuvaNode>();
    m_chuva = chuva.get();
    m_raiz.addChild(std::move(chuva));
    m_raiz.addChild(m_relogio.montar());

    auto botao = [](Button** saida, bool principal, std::string texto, std::function<void()> ao) {
      return ui::button({
          .out = saida,
          .text = std::move(texto),
          .fontSize = e::tCorpo,
          .controlHeight = e::alturaBotao,
          .customPalette = norvald::efeito::paletaBotao(principal),
          .paddingH = e::respiroBotao,
          .radius = e::raioBotao,
          .onClick = std::move(ao),
      });
    };

    auto cartao = ui::flex(
        FlexDirection::Vertical,
        {
            .out = &m_cartao,
            .align = FlexAlign::Center,
            .gap = e::rBloco,
            .padding = e::rCartao,
            .fill = e::vidro(),
            .radius = e::raioPainel,
            .border = e::aro(),
            .width = kLarguraCartao,
        }
    );
    cartao->addChild(botao(&m_usuario, false, "", [this] { m_acoes.trocarUsuario(); }));
    auto campo = ui::flex(
        FlexDirection::Horizontal,
        {
            .align = FlexAlign::Center,
            .justify = FlexJustify::Center,
            .paddingH = e::rBloco,
            .fill = e::cartao(),
            .radius = e::raioControle,
            .border = e::cobre(0.7F),
            .width = kLarguraDentro,
            .height = e::alturaLinhaAjuste - e::rBloco,
        }
    );
    campo->addChild(ui::label({.out = &m_campo, .text = std::string("Senha"), .fontSize = e::tSubtitulo, .maxLines = 1}));
    cartao->addChild(std::move(campo));
    cartao->addChild(ui::label({
        .out = &m_aviso,
        .text = std::string(""),
        .fontSize = e::tCorpo,
        .maxWidth = kLarguraDentro,
        .maxLines = 3,
        .textAlign = TextAlign::Center,
        .visible = false,
        .participatesInLayout = false,
    }));
    cartao->addChild(botao(&m_entrar, true, "Entrar", [this] { m_acoes.entrar(); }));
    m_raiz.addChild(std::move(cartao));

    // numa pílula de vidro: soltos sobre um papel de parede claro os botões sumiam (captura de 22/12)
    auto rodape = ui::flex(
        FlexDirection::Horizontal,
        {
            .out = &m_rodape,
            .align = FlexAlign::Center,
            .gap = e::rGrupo,
            .padding = e::rGrupo,
            .fill = e::vidro(),
            .radius = e::raioFlutuante,
            .border = e::aro(),
        }
    );
    rodape->addChild(botao(&m_sessao, false, "", [this] { m_acoes.trocarSessao(); }));
    rodape->addChild(botao(nullptr, false, "Tela de texto", [this] { m_acoes.telaDeTexto(); }));
    rodape->addChild(botao(&m_reiniciar, false, "Reiniciar", [this] { m_acoes.reiniciar(); }));
    rodape->addChild(botao(&m_desligar, false, "Desligar", [this] { m_acoes.desligar(); }));
    m_raiz.addChild(std::move(rodape));
  }

  void TelaEntrada::mostrar(const EstadoTela& estado) {
    m_estado = estado;
    if (m_superficie != nullptr) {
      m_superficie->requestLayout();
    }
  }

  void TelaEntrada::arrumar() {
    const auto largura = static_cast<float>(m_superficie->width());
    const auto altura = static_cast<float>(m_superficie->height());
    if (largura <= 0.0F || altura <= 0.0F || m_cartao == nullptr) {
      return;
    }
    m_render.makeCurrent(m_superficie->renderTarget());
    Renderer& renderer = m_superficie->renderTarget().renderer();
    UiPhaseScope fase(UiPhase::Layout);

    m_usuario->setText(m_estado.usuario);
    m_usuario->setEnabled(m_estado.variosUsuarios);
    if (m_estado.ocultos > 0) {
      m_campo->setText(pontos(m_estado.ocultos));
      m_campo->setColor(e::tinta());
    } else if (!m_estado.aberto.empty()) {
      m_campo->setText(m_estado.aberto);
      m_campo->setColor(e::tinta());
    } else {
      m_campo->setText(m_estado.pergunta);
      m_campo->setColor(e::tinta2());
    }
    m_aviso->setText(m_estado.aviso);
    m_aviso->setColor(m_estado.erro ? e::erro() : e::tinta2());
    m_aviso->setVisible(!m_estado.aviso.empty());
    m_aviso->setParticipatesInLayout(!m_estado.aviso.empty());
    m_entrar->setEnabled(!m_estado.ocupada);
    m_entrar->setText(m_estado.ocupada ? "Entrando..." : "Entrar");
    m_sessao->setText("Sessão: " + m_estado.sessao);
    m_sessao->setVisible(m_estado.variasSessoes);
    m_sessao->setParticipatesInLayout(m_estado.variasSessoes);
    m_reiniciar->setText(m_estado.confirmaReiniciar ? "Confirmar: reiniciar" : "Reiniciar");
    m_desligar->setText(m_estado.confirmaDesligar ? "Confirmar: desligar" : "Desligar");

    m_raiz.setSize(largura, altura);
    for (const auto& filho : m_raiz.children()) {
      if (filho->zIndex() < 0) {
        filho->setSize(largura, altura);
      }
    }
    if (m_imagem != nullptr && m_imagem->sourcePath().empty()) {
      m_imagem->setAsyncReadyCallback([this] { m_superficie->requestRedraw(); });
      (void)m_imagem->setSourceFile(renderer, m_fundo);
    }
    m_chuva->setSize(largura, altura);
    m_chuva->definirArea(largura, altura);
    if (m_chuva->chuva().gotas().empty()) {
      m_chuva->preaquecer(12.0F);
    }

    const LayoutSize rodape = m_rodape->measure(renderer, LayoutConstraints::available(largura, altura));
    const float yRodape = altura - rodape.height - e::rCartao;
    m_rodape->arrange(renderer, LayoutRect{(largura - rodape.width) * 0.5F, yRodape, rodape.width, rodape.height});
    const LayoutSize cartao = m_cartao->measure(renderer, LayoutConstraints::available(kLarguraCartao, altura));
    const float yCartao =
        std::max(e::rCartao, std::min(altura * 0.62F, yRodape - cartao.height - e::rCartao));
    m_cartao->arrange(renderer, LayoutRect{(largura - cartao.width) * 0.5F, yCartao, cartao.width, cartao.height});
    m_relogio.arrumar(renderer, largura, altura, yCartao - e::rCartao, e::rCartao);
    m_desenhada = true;
  }

  void TelaEntrada::passoChuva() {
    const auto agora = std::chrono::steady_clock::now();
    const float dt = std::chrono::duration<float>(agora - m_ultimoPasso).count();
    m_ultimoPasso = agora;
    if (m_desenhada) {
      m_chuva->avancar(dt);
      m_superficie->requestRedraw();
    }
  }

  bool TelaEntrada::ponteiro(const PointerEvent& ev) {
    if (m_superficie == nullptr || ev.surface != m_superficie->wlSurface()) {
      return false;
    }
    const auto x = static_cast<float>(ev.sx);
    const auto y = static_cast<float>(ev.sy);
    switch (ev.type) {
    case PointerEvent::Type::Enter:
      m_entrada.pointerEnter(x, y, ev.serial);
      break;
    case PointerEvent::Type::Leave:
      m_entrada.pointerLeave();
      break;
    case PointerEvent::Type::Motion:
      m_entrada.pointerMotion(x, y, ev.serial);
      break;
    case PointerEvent::Type::Button:
      m_entrada.pointerButton(x, y, ev.button, ev.pressed, ev.serial, ev.time, ev.touch);
      break;
    case PointerEvent::Type::Axis:
      break;
    }
    if (m_superficie != nullptr && (m_raiz.paintDirty() || m_raiz.layoutDirty())) {
      m_superficie->requestRedraw();
    }
    return true;
  }

} // namespace norvald::entrada
