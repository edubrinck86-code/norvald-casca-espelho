#include "shell/norvald/apps_panel.h"

#include "compositors/compositor_platform.h"
#include "config/config_service.h"
#include "core/deferred_call.h"
#include "render/animation/animation_manager.h"
#include "shell/norvald/efeito_toque.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/panel/panel_manager.h"
#include "system/desktop_entry.h"
#include "system/desktop_entry_launch.h"
#include "ui/builders.h"
#include "ui/controls/glyph.h"
#include "ui/controls/image.h"
#include "ui/controls/input.h"
#include "ui/controls/scroll_view.h"

#include <algorithm>
#include <cctype>

namespace e = norvald::estilo;

namespace {

  // 21/12 (UX com ele): 8 colunas mais justas para os apps caberem sem rolar; nome em até 2 linhas
  constexpr int kColunas = 8;
  constexpr float kLarguraItem = 104.0F;
  constexpr float kIcone = 66.0F;       // o quadro de vidro
  constexpr float kIconeDentro = 42.0F; // o ícone do app dentro do quadro
  constexpr float kVaoNome = 8.0F;
  constexpr float kAlturaNome = 34.0F;  // 2 linhas de 13 px
  constexpr float kVaoLinhas = 18.0F;
  constexpr float kVaoColunas = 14.0F;
  constexpr float kLarguraBusca = 420.0F;
  constexpr float kAlturaItem = kIcone + kVaoNome + kAlturaNome;
  // o que não é grade, de cima para baixo: respiro, busca, respiro, (grade), lugar do dock
  // 22/12 (ele): o vidro deixa de ocupar a tela toda; abraça a grade com respiro igual dos 4 lados, sempre no
  // centro (a largura sai das colunas), um pouco mais longe do topo; a área de clique de fora continua cheia
  constexpr float kMargemTopo = 44.0F;  // do alto da tela até o vidro
  constexpr float kRespiro = 36.0F;     // dentro do vidro: em cima, embaixo e dos lados
  constexpr float kTopo = kMargemTopo + kRespiro;
  constexpr float kAlturaBusca = 40.0F;
  constexpr float kDepoisBusca = 30.0F;
  constexpr float kRodape = 28.0F;   // o véu já termina acima do dock

  std::string minusculas(std::string_view s) {
    std::string out(s);
    std::ranges::transform(out, out.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
  }

  // o fundo do protótipo é rgba(8,14,11,.55) COM desfoque; o labwc não desfoca, então escurece mais
  // 21/12: o Wayfire 0.9 desfoca a casca pela regra blur_by_default (app_id noctalia-panel); com o desfoque o véu
  // volta ao do protótipo (.55), com cantos redondos e borda fina
  ColorSpec veu() { return e::vidro(); }

} // namespace

NorvaldAppsPanel::NorvaldAppsPanel(ControlCenterServices services) : m_svc(services) {}

NorvaldAppsPanel::~NorvaldAppsPanel() = default;

InputArea* NorvaldAppsPanel::initialFocusArea() const {
  return m_entrada != nullptr ? m_entrada->inputArea() : nullptr;
}

void NorvaldAppsPanel::fechar() {
  DeferredCall::callLater([] { PanelManager::instance().closePanelById("apps"); });
}

void NorvaldAppsPanel::abrir(const DesktopEntry& app) {
  std::string token;
  wl_output* saida = nullptr;
  if (m_svc.platform != nullptr) {
    if (auto ctx = PanelManager::instance().popupParentContextForPanel("apps"); ctx.has_value()) {
      saida = ctx->output;
      if (m_svc.platform->hasXdgActivation()) {
        token = m_svc.platform->requestActivationToken(ctx->surface);
      }
    }
    m_svc.platform->prepareAppLaunchOnOutput(saida);
  }
  desktop_entry_launch::LaunchOptions opcoes{
      .activationToken = std::move(token),
      .runAsSystemdService = m_svc.config != nullptr && m_svc.config->config().shell.launchAppsAsSystemdServices,
      .customCommand = m_svc.config != nullptr ? m_svc.config->config().shell.launchAppsCustomCommand : std::string{},
      .dbusActivatable = app.dbusActivatable,
      .dbusAppId = app.id,
  };
  (void)desktop_entry_launch::launchEntry(app, opcoes);
  fechar();
}

void NorvaldAppsPanel::create() {
  const float s = contentScale();
  auto raiz = ui::column({.out = &m_raiz, .align = FlexAlign::Center, .gap = 0.0F});
  raiz->addChild(ui::box({.configure = [this, s](Box& b) {
    m_veu = &b;
    b.setParticipatesInLayout(false);
    b.setStyle(RoundedRectStyle{.fill = e::corVidro(), .border = resolveColorSpec(e::aro()), .radius = Radii(e::raioPainel * s), // aro de cobre (ele, 22/12)
                                .borderWidth = 1.0F});
  }}));

  // clicar fora dos ícones fecha, como no Mac
  raiz->addChild(ui::inputArea({.x = 0.0F, .y = 0.0F, .participatesInLayout = false,
                                .onClick = [this](const InputArea::PointerData&) { fechar(); }}));

  raiz->addChild(ui::row({.height = kTopo * s}));
  // 21/12: busca em pílula, como a da Central e o protótipo (a borda clara quadrada destoava)
  auto entrada = ui::input({.out = &m_entrada,
                            .placeholder = "Buscar app",
                            .fontSize = e::tCorpo * s,
                            .controlHeight = kAlturaBusca * s,
                            .horizontalPadding = 0.0F,
                            .clearButtonEnabled = false,
                            .frameVisible = false,
                            .flexGrow = 1.0F,
                            .onChange = [this](const std::string& texto) {
                              m_busca = minusculas(texto);
                              m_gradeSuja = true;
                              PanelManager::instance().refreshPanel("apps");
                            },
                            .onSubmit = [this](const std::string&) {
                              // ↵ abre o primeiro da busca
                              if (!m_visiveis.empty() && !m_busca.empty()) {
                                const DesktopEntry* app = m_visiveis.front();
                                DeferredCall::callLater([this, app] { abrir(*app); });
                              }
                            }});
  raiz->addChild(ui::row({.out = &m_pilula, .align = FlexAlign::Center, .gap = e::e3 * s, .paddingH = e::e4 * s,
                          .fill = e::navHover(),
                          .radius = e::raioPilula * s, .border = e::linha(), .borderWidth = 1.0F,
                          .width = kLarguraBusca * s, .height = kAlturaBusca * s},
                         ui::glyph({.glyph = "search", .glyphSize = e::iBotao * s, .color = e::tinta3()}), std::move(entrada)));
  // v4 (atlas 9): o foco acende um anel de cobre que se apaga uma vez; a borda fina volta depois
  if (m_entrada != nullptr) {
    m_entrada->setOnFocusGain([this] {
      norvald::efeito::anel(m_animations, m_pilula, [this] {
        if (m_pilula != nullptr) {
          m_pilula->setBorder(e::linha(), 1.0F);
        }
      });
    });
  }
  raiz->addChild(ui::row({.height = kDepoisBusca * s}));
  // 14/12: largura das colunas; sem ela a rolagem nascia com ~2 ícones de largura e cortava o resto da linha.
  // 21/12: a altura é medida em fileiras inteiras (doLayout), para nunca mostrar ícone cortado.
  raiz->addChild(ui::scrollView({.out = &m_rolagem, .scrollbarVisible = false, .viewportPaddingH = 0.0F,
                                 .viewportPaddingV = 0.0F,
                                 .width = (kColunas * kLarguraItem + (kColunas - 1) * kVaoColunas) * s,
                                 .height = kAlturaItem * s}));
  if (m_rolagem != nullptr) {
    m_rolagem->setMinScrollWheelStep((kAlturaItem + kVaoLinhas) * s); // a roda anda fileira por fileira
  }
  raiz->addChild(ui::row({.flexGrow = 1.0F}));
  m_gradeSuja = true;
  setRoot(std::move(raiz));
}

void NorvaldAppsPanel::refazerGrade() {
  if (m_rolagem == nullptr) {
    return;
  }
  const float s = contentScale();
  Flex* conteudo = m_rolagem->content();
  if (m_animations != nullptr) {
    m_animations->cancel(m_cascataId); // a onda mexe nos filhos que vão sair daqui
  }
  m_cascataId = 0;
  conteudo->clearChildren();
  conteudo->setAlign(FlexAlign::Center);
  conteudo->setGap(kVaoLinhas * s);
  m_imagens.clear();
  m_visiveis.clear();

  const auto apps = desktopEntriesSnapshot();
  if (apps != nullptr) {
    for (const auto& app : *apps) {
      if (app.noDisplay || app.hidden || app.name.empty()) {
        continue;
      }
      if (!m_busca.empty() && app.nameLower.find(m_busca) == std::string::npos
          && app.keywordsLower.find(m_busca) == std::string::npos
          && app.genericNameLower.find(m_busca) == std::string::npos) {
        continue;
      }
      m_visiveis.push_back(&app);
    }
  }
  std::ranges::sort(m_visiveis, [](const DesktopEntry* a, const DesktopEntry* b) { return a->nameLower < b->nameLower; });

  Flex* linha = nullptr;
  for (std::size_t i = 0; i < m_visiveis.size(); ++i) {
    if (i % kColunas == 0) {
      linha = static_cast<Flex*>(conteudo->addChild(ui::row({.align = FlexAlign::Start, .gap = kVaoColunas * s})));
    }
    const DesktopEntry* app = m_visiveis[i];
    Image* imagem = nullptr;
    auto icone = std::make_unique<Image>();
    imagem = icone.get();
    icone->setFrameSize(kIconeDentro * s, kIconeDentro * s);
    icone->setFit(ImageFit::Contain);

    // quadro de vidro do protótipo (.app .fundo, aprovado em 12/12): todo app no mesmo quadro, o ícone dele dentro
    Flex* quadroNo = nullptr;
    auto quadro = ui::row({.out = &quadroNo, .align = FlexAlign::Center, .justify = FlexJustify::Center,
                           .fill = e::porModo(e::rgb(0xe2eeda, 0.10F), e::rgb(e::kLinhaClara, 0.06F)), .radius = 18 * s,
                           .border = e::porModo(e::rgb(0xffffff, 0.10F), e::rgb(e::kLinhaClara, 0.14F)), .borderWidth = 1.0F,
                           .width = kIcone * s, .height = kIcone * s},
                          std::move(icone));

    auto item = ui::column(
        {.align = FlexAlign::Center, .gap = kVaoNome * s, .width = kLarguraItem * s},
        std::move(quadro),
        ui::label({.text = app->name, .fontSize = e::tCorpo * s, .color = e::tinta(), .maxWidth = kLarguraItem * s,
                   .maxLines = 2, .textAlign = TextAlign::Center})
    );
    // 14/12: a área de clique não mede o filho; sem tamanho ela valia zero e os ícones se amontoavam
    auto area = ui::inputArea(
        {.width = kLarguraItem * s, .height = kAlturaItem * s,
         // v4: o quadro afunda ao apertar (.96) e volta com mola; sair da área solta sem abrir
         .onLeave = [this, quadroNo] { norvald::efeito::aperto(m_animations, quadroNo, nullptr, false); },
         .onPress = [this, quadroNo](const InputArea::PointerData&) {
           norvald::efeito::aperto(m_animations, quadroNo, nullptr, true);
         },
         .onClick = [this, app](const InputArea::PointerData&) {
           DeferredCall::callLater([this, app] { abrir(*app); });
         }},
        std::move(item)
    );
    linha->addChild(std::move(area));

    m_imagens.push_back({.imagem = imagem, .caminho = {}, .pronto = false});
    const std::string& caminho = m_icones.resolve(app->icon.empty() ? "application-x-executable" : app->icon,
                                                  static_cast<int>(kIconeDentro * s));
    m_imagens.back().caminho =
        !caminho.empty() ? caminho : m_icones.resolve("application-x-executable", static_cast<int>(kIcone * s));
  }
  if (m_visiveis.empty()) {
    conteudo->addChild(ui::label({.text = "Nenhum app com esse nome.", .fontSize = e::tCorpo * s, .color = e::tinta3()}));
  }
  m_gradeSuja = false;
}

void NorvaldAppsPanel::onOpen(std::string_view /*context*/) {
  // 22/12: a leitura caiu bem na hora em que um instalador fechou /usr/share; ficaram 13 apps de 32 e a pasta sem vigia
  refreshDesktopEntriesIfSourcesChanged();
  (void)desktopEntries();
  m_busca.clear();
  m_gradeSuja = true;
  m_cascataPendente = true;
}

void NorvaldAppsPanel::onClose() {
  if (m_animations != nullptr) {
    m_animations->cancel(m_cascataId);
  }
  m_cascataId = 0;
  m_pilula = nullptr;
  m_raiz = nullptr;
  m_entrada = nullptr;
  m_rolagem = nullptr;
  m_imagens.clear();
  m_visiveis.clear();
  clearReleasedRoot();
}

void NorvaldAppsPanel::doLayout(Renderer& renderer, float width, float height) {
  if (m_raiz == nullptr) {
    return;
  }
  m_raiz->setSize(width, height);
  if (m_rolagem != nullptr) {
    // quantas fileiras inteiras cabem; a grade mostra só fileiras inteiras
    const float s = contentScale();
    const float livre = height - (kTopo + kAlturaBusca + kDepoisBusca + kRespiro + kRodape) * s;
    const float passo = (kAlturaItem + kVaoLinhas) * s;
    int fileiras = std::max(1, static_cast<int>((livre + kVaoLinhas * s) / passo));
    // o vidro termina na última fileira de apps (sem a busca, para não encolher enquanto digita)
    if (m_busca.empty() && !m_visiveis.empty()) {
      m_fileirasApps = static_cast<int>((m_visiveis.size() + kColunas - 1) / kColunas);
    }
    if (m_fileirasApps > 0) fileiras = std::min(fileiras, m_fileirasApps);
    const float alturaGrade = fileiras * passo - kVaoLinhas * s;
    m_rolagem->setSize(m_rolagem->width(), alturaGrade);
    if (m_veu != nullptr) {
      const float w = m_rolagem->width() + 2 * kRespiro * s;
      const float h = (kRespiro + kAlturaBusca + kDepoisBusca + kRespiro) * s + alturaGrade;
      m_veu->setPosition(std::round((width - w) / 2), kMargemTopo * s);
      m_veu->setSize(w, h);
    }
  }
  m_raiz->layout(renderer);
  // a área de clique de fora cobre tudo; os ícones ficam por cima dela
  if (!m_raiz->children().empty()) {
    if (auto* fundo = dynamic_cast<InputArea*>(m_raiz->children().front().get()); fundo != nullptr) {
      fundo->setFrameSize(width, height);
    }
  }
}

void NorvaldAppsPanel::doUpdate(Renderer& renderer) {
  if (m_raiz == nullptr) {
    return;
  }
  if (m_gradeSuja) {
    refazerGrade();
    if (m_cascataPendente && m_rolagem != nullptr) {
      // cada fileira de 8 é um bloco: 0, 40, 80 e 120 ms, como o .g-apps do protótipo
      m_cascataId = norvald::efeito::cascata(m_animations, m_rolagem->content(), contentScale());
    }
    m_cascataPendente = false;
  }
  for (auto& icone : m_imagens) {
    if (!icone.pronto && icone.imagem != nullptr && !icone.caminho.empty()) {
      icone.pronto = icone.imagem->setSourceFile(
          renderer, icone.caminho, {.targetSize = static_cast<int>(kIconeDentro * contentScale()), .mipmap = true}
      );
    }
  }
}
