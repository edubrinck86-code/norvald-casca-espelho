#include "shell/norvald/tarefas_janela.h"

#include "config/config_service.h"
#include "core/log.h"
#include "render/core/render_styles.h"
#include "render/render_context.h"
#include "shell/norvald/google_tarefas.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/norvald/tarefas_pecas.h"
#include "ui/builders.h"
#include "wayland/wayland_connection.h"

#include <algorithm>
#include <cmath>

namespace e = norvald::estilo;
namespace pecas = norvald::tarefas::pecas;

namespace norvald {
  std::function<void()>& abrirTarefas() {
    static std::function<void()> f;
    return f;
  }
} // namespace norvald

namespace {

  constexpr Logger kLog("tarefas");

  // #j-tarefas do protótipo: 1120×620 com a lateral de 230 e o detalhe de 600
  constexpr float kLargura = 1120.0F;
  constexpr float kAltura = 660.0F;
  constexpr float kLarguraLateral = 230.0F;
  constexpr float kLarguraDetalhe = 600.0F;
  constexpr float kAlturaBarra = 44.0F;

  std::unique_ptr<Button> botaoJanela(const char* glifo, float s, bool fecha, std::function<void()> acao) {
    auto p = norvald::paletas::icone();
    p.hover.bg = e::fio(0.10F, 0.09F);
    if (fecha) {
      p.hover.bg = e::porModo(e::rgb(0x7a2830, 0.55F), e::rgb(0x7a2830, 0.28F)); // o mesmo vinho do Arquivos
      p.hover.label = e::tinta();
      p.pressed = p.hover;
    }
    return ui::button({.glyph = std::string(glifo), .glyphSize = e::iTexto * s, .customPalette = p, .radius = 7 * s,
                       .width = 30 * s, .height = 26 * s, .onClick = std::move(acao)});
  }

} // namespace

NorvaldTarefasJanela::~NorvaldTarefasJanela() {
  m_surface.reset();
  destruir();
}

void NorvaldTarefasJanela::initialize(WaylandConnection& wayland, RenderContext* render, ConfigService* config,
                                      norvald::GoogleTarefas* servico) {
  m_wayland = &wayland;
  m_render = render;
  m_config = config;
  m_servico = servico;
}

float NorvaldTarefasJanela::escala() const {
  return m_config != nullptr ? std::max(0.1F, m_config->config().accessibility.uiScale) : 1.0F;
}

bool NorvaldTarefasJanela::ownsKeyboardSurface(wl_surface* surface) const noexcept {
  return aberta() && surface != nullptr && surface == m_surface->wlSurface();
}

void NorvaldTarefasJanela::abrir() {
  if (m_servico == nullptr || m_wayland == nullptr || m_render == nullptr || !m_wayland->hasXdgShell()) {
    return;
  }
  m_servico->atualizar();
  if (aberta()) {
    return;
  }
  m_vista = Vista::Hoje;
  wl_output* saida = m_wayland->lastPointerOutput();
  m_surface = std::make_unique<ToplevelSurface>(*m_wayland);
  m_surface->setRenderContext(m_render);
  m_surface->setAnimationManager(&m_animacoes);
  m_surface->setClosedCallback([this] {
    destruir();
    m_surface.reset();
  });
  m_surface->setConfigureCallback([this](std::uint32_t, std::uint32_t) {
    if (m_surface != nullptr) {
      m_surface->requestLayout();
    }
  });
  m_surface->setPrepareFrameCallback([this](bool, bool) { prepareFrame(); });
  m_surface->setUpdateCallback([] {});

  const float s = escala();
  ToplevelSurfaceConfig cfg{
      .width = static_cast<std::uint32_t>(std::round(kLargura * s)),
      .height = static_cast<std::uint32_t>(std::round(kAltura * s)),
      .minWidth = static_cast<std::uint32_t>(std::round(760 * s)),
      .minHeight = static_cast<std::uint32_t>(std::round(440 * s)),
      .title = "Tarefas",
      .appId = "norvald-tarefas",
  };
  if (!m_surface->initialize(saida, cfg)) {
    kLog.warn("tarefas: não deu para criar a janela");
    m_surface.reset();
    return;
  }
  m_ponteiroDentro = false;
}

void NorvaldTarefasJanela::fechar() {
  if (m_surface != nullptr) {
    m_surface->close();
  }
}

void NorvaldTarefasJanela::destruir() {
  efetivarConclusoes();
  m_entrada.setSceneRoot(nullptr);
  if (m_surface != nullptr) {
    m_surface->setSceneRoot(nullptr);
  }
  m_animacoes.cancelAll();
  m_linhas.clear();
  m_raiz = m_lateral = m_centro = m_detCorpo = m_chips = nullptr;
  m_rolagemCentro = nullptr;
  m_campoBusca = m_campoNome = m_campoDescricao = m_campoLista = nullptr;
  m_det = m_toast = nullptr;
  m_cena.reset();
  m_compor = {};
  m_detalheId.clear();
  m_busca.clear();
  m_novaLista = false;
  m_aviso.clear();
  m_desfazer = {};
  m_prazoAviso.stop();
  m_larguraCentro = 0.0F;
  m_detX = 0.0F;
  m_detSaindo = m_removerDet = false;
  m_sujoLateral = m_sujoCentro = m_sujoDetalhe = m_sujoAviso = true;
}

void NorvaldTarefasJanela::sujar(bool lateral, bool centro, bool detalhe) {
  m_sujoLateral = m_sujoLateral || lateral;
  m_sujoCentro = m_sujoCentro || centro;
  m_sujoDetalhe = m_sujoDetalhe || detalhe;
  if (m_surface != nullptr) {
    m_surface->requestLayout();
  }
}

void NorvaldTarefasJanela::servicoMudou() {
  if (aberta()) {
    sujar(true, true, true);
  }
}

bool NorvaldTarefasJanela::focoDentro(const Node* raiz) const {
  for (const Node* n = m_entrada.focusedArea(); n != nullptr; n = n->parent()) {
    if (n == raiz) return true;
  }
  return false;
}

void NorvaldTarefasJanela::limpar(Node* caixa) {
  if (focoDentro(caixa)) {
    m_entrada.setFocus(nullptr);
  }
  while (!caixa->children().empty()) {
    (void)caixa->removeChild(caixa->children().back().get());
  }
}

void NorvaldTarefasJanela::pintar() {
  if (m_surface == nullptr || m_cena == nullptr) return;
  if (m_cena->layoutDirty()) {
    m_surface->requestLayout();
  } else if (m_cena->paintDirty()) {
    m_surface->requestRedraw();
  }
}

void NorvaldTarefasJanela::prepareFrame() {
  if (m_render == nullptr || m_surface == nullptr) return;
  const auto largura = static_cast<float>(m_surface->width());
  const auto altura = static_cast<float>(m_surface->height());
  if (largura <= 0 || altura <= 0) return;

  m_render->makeCurrent(m_surface->renderTarget());
  Renderer& renderer = m_surface->renderTarget().renderer();
  if (m_cena == nullptr) {
    montar(largura, altura);
  }
  const float s = escala();
  m_cena->setSize(largura, altura);
  m_cena->children().front()->setSize(largura, altura); // o vidro
  m_raiz->setSize(largura, altura);

  // a coluna de texto acompanha a janela
  if (const float meio = std::max(1.0F, largura - kLarguraLateral * s - 1.0F); meio != m_larguraCentro) {
    m_larguraCentro = meio;
    m_sujoCentro = true;
  }
  if (m_sujoLateral) refazerLateral();
  if (m_sujoCentro) refazerCentro();
  m_raiz->layout(renderer);

  // o painel do detalhe fica por cima da lista, preso à direita
  if (m_removerDet && m_det != nullptr) {
    if (focoDentro(m_det)) m_entrada.setFocus(nullptr);
    (void)m_cena->removeChild(m_det);
    m_det = nullptr;
    m_detCorpo = nullptr;
    m_removerDet = m_detSaindo = false;
  }
  if (m_sujoDetalhe) refazerDetalhe();
  if (m_det != nullptr) {
    const float topo = kAlturaBarra * s + 1.0F;
    const float l = std::min(kLarguraDetalhe * s, largura - kLarguraLateral * s);
    m_det->setSize(l, altura - topo);
    m_det->setPosition(largura - l * m_detX, topo);
    for (auto& filho : m_det->children()) {
      filho->setSize(l, altura - topo);
    }
    if (m_detCorpo != nullptr) m_detCorpo->layout(renderer);
  }

  if (m_sujoAviso) refazerAviso();
  if (m_toast != nullptr) {
    auto* caixa = static_cast<Flex*>(m_toast);
    caixa->layout(renderer);
    caixa->setPosition(std::max(0.0F, (largura - caixa->width()) / 2), altura - caixa->height() - e::rBloco * s);
  }

  if (m_focarCompor && m_campoNome != nullptr) {
    m_focarCompor = false;
    m_entrada.setFocus(m_campoNome->inputArea());
  }
  if (m_focarDescricao && m_campoDescricao != nullptr) {
    m_focarDescricao = false;
    m_entrada.setFocus(m_campoDescricao->inputArea());
  }
  if (m_focarNovaLista && m_campoLista != nullptr) {
    m_focarNovaLista = false;
    m_entrada.setFocus(m_campoLista->inputArea());
  }
  if (m_focarBusca && m_campoBusca != nullptr) {
    m_focarBusca = false;
    m_entrada.setFocus(m_campoBusca->inputArea());
  }
}

void NorvaldTarefasJanela::montar(float largura, float altura) {
  const float s = escala();
  m_cena = ui::node({});
  m_cena->setSize(largura, altura);
  // cada nó herda o gerente e cancela as próprias animações ao ser destruído (linha que esmaece, painel)
  m_cena->setAnimationManager(&m_animacoes);
  m_cena->addChild(ui::box({.width = largura, .height = altura, .configure = [s](Box& b) {
                              b.setStyle(RoundedRectStyle{.fill = e::corVidro(e::kAlfaVidroJanela),
                                                          .border = e::fioCor(0.11F, 0.14F),
                                                          .radius = Radii(e::raioFlutuante * s),
                                                          .borderWidth = 1.0F});
                            }}));

  auto raiz = ui::column({.out = &m_raiz, .align = FlexAlign::Stretch, .gap = 0.0F, .width = largura,
                          .height = altura});
  auto barra = ui::row({.align = FlexAlign::Center, .gap = e::rColado * s, .paddingH = e::rBloco * s,
                        .height = kAlturaBarra * s});
  barra->addChild(ui::label({.text = "Tarefas", .fontSize = e::tTitulo * s, .fontFamily = e::fonteSerifa,
                             .color = e::tinta()}));
  barra->addChild(ui::row({.height = 1.0F, .flexGrow = 1.0F}));
  barra->addChild(botaoJanela("minus", s, false, [this] {
    if (m_surface) m_surface->minimize();
  }));
  barra->addChild(botaoJanela("square", s, false, [this] {
    if (m_surface) m_surface->toggleMaximized();
  }));
  barra->addChild(botaoJanela("x", s, true, [this] { fechar(); }));
  raiz->addChild(std::move(barra));
  raiz->addChild(pecas::fio());

  auto corpo = ui::row({.align = FlexAlign::Stretch, .gap = 0.0F, .flexGrow = 1.0F});

  // lateral: o que não pode perder o foco (busca) fica fora da parte que é refeita
  auto lado = ui::column({.align = FlexAlign::Stretch, .gap = e::rColado * s, .padding = e::rGrupo * s,
                          .width = kLarguraLateral * s});
  auto paleta = norvald::paletas::navegacao();
  paleta.normal.label = e::cobre();
  paleta.hover.label = e::cobre();
  lado->addChild(ui::button({.text = "Adicionar tarefa", .glyph = "plus", .fontSize = e::tCorpo * s,
                             .glyphSize = e::iBotao * s, .contentAlign = ButtonContentAlign::Start,
                             .customPalette = paleta, .paddingV = e::rGrupo * s, .paddingH = e::rGrupo * s,
                             .gap = e::rGrupo * s, .radius = e::raioControle * s,
                             .onClick = [this] { abrirComposicao(); }}));
  lado->addChild(ui::input({.out = &m_campoBusca,
                            .placeholder = "Buscar tarefas",
                            .fontSize = e::tCorpo * s,
                            .controlHeight = e::alturaBotao * s,
                            .onChange = [this](const std::string& t) {
                              m_busca = t;
                              if (!t.empty()) {
                                if (m_vista != Vista::Busca) m_vista = Vista::Busca;
                              } else if (m_vista == Vista::Busca) {
                                m_vista = Vista::Hoje;
                              }
                              m_sel.clear();
                              m_rolaCentro.offset = 0.0F;
                              sujar(true, true, false);
                            },
                            .onSubmit = [this](const std::string&) {
                              m_entrada.setFocus(nullptr);
                              selecionar(1);
                            }}));
  auto rolaLado = ui::scrollView({.state = &m_rolaLateral, .scrollbarVisible = false, .viewportPaddingH = 0.0F,
                                  .viewportPaddingV = 0.0F, .flexGrow = 1.0F});
  m_lateral = rolaLado->content();
  m_lateral->setAlign(FlexAlign::Stretch);
  m_lateral->setGap(0.0F);
  lado->addChild(std::move(rolaLado));
  corpo->addChild(std::move(lado));
  corpo->addChild(ui::box({.fill = e::linha(), .width = 1.0F}));
  corpo->addChild(ui::column({.out = &m_centro, .align = FlexAlign::Stretch, .gap = 0.0F, .flexGrow = 1.0F}));
  raiz->addChild(std::move(corpo));
  m_cena->addChild(std::move(raiz));

  m_entrada.setTextInputContext(m_surface->wlSurface(), m_wayland->textInputService());
  m_entrada.setCursorShapeCallback([this](std::uint32_t serial, std::uint32_t forma) {
    m_wayland->setCursorShape(serial, forma);
  });
  m_entrada.setSceneRoot(m_cena.get());
  m_surface->setSceneRoot(m_cena.get());
  m_sujoLateral = m_sujoCentro = m_sujoDetalhe = m_sujoAviso = true;
}

void NorvaldTarefasJanela::refazerAviso() {
  m_sujoAviso = false;
  if (m_toast != nullptr) {
    (void)m_cena->removeChild(m_toast);
    m_toast = nullptr;
  }
  if (m_aviso.empty()) return;
  const float s = escala();
  auto caixa = ui::row({.align = FlexAlign::Center, .gap = e::rBloco * s, .paddingV = e::rGrupo * s,
                        .paddingH = e::rBloco * s, .fill = e::vidro(1.0F), .radius = e::raioFlutuante * s,
                        .border = e::linhaForte()});
  caixa->addChild(pecas::texto(m_aviso, e::tCorpo * s, e::tinta()));
  if (m_desfazer) {
    caixa->addChild(pecas::linkCobre("Desfazer", s, [this] { desfazer(); }));
  }
  m_toast = m_cena->addChild(std::move(caixa));
  m_toast->setZIndex(2); // por cima do detalhe
}
