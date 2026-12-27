#include "shell/norvald/grade_apps.h"

#include "core/deferred_call.h"
#include "core/input/keybind_matcher.h"
#include "i18n/i18n.h"
#include "render/core/renderer.h"
#include "render/scene/input_area.h"
#include "shell/panel/panel_manager.h"
#include "system/desktop_entry.h"
#include "ui/builders.h"
#include "ui/controls/image.h"
#include "ui/controls/input.h"
#include "ui/controls/scroll_view.h"
#include "ui/norvald_estilo.h"
#include "ui/style.h"
#include "util/string_utils.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>

namespace e = norvald::estilo;

namespace {

  constexpr std::size_t kColunas = 8;
  constexpr std::size_t kFileirasVisiveis = 5;
  constexpr float kLarguraItem = 104.0F;
  constexpr float kQuadro = 66.0F;
  constexpr float kIcone = 42.0F;
  constexpr float kRaioQuadro = 18.0F;
  constexpr float kVaoNome = 8.0F;
  constexpr float kAlturaNome = 34.0F; // two lines
  constexpr float kAlturaItem = kQuadro + kVaoNome + kAlturaNome;
  constexpr float kVaoColunas = 14.0F;
  constexpr float kVaoFileiras = 18.0F;
  constexpr float kRespiro = 20.0F; // on top of the panel's own padding
  constexpr float kLarguraBusca = 420.0F;
  constexpr float kAlturaBusca = 40.0F;
  constexpr float kDepoisBusca = 28.0F;
  constexpr float kLarguraGrade = kColunas * kLarguraItem + (kColunas - 1) * kVaoColunas;
  constexpr float kPassoFileiraMs = 40.0F;
  constexpr const char* kIconePadrao = "application-x-executable";

  float alturaGrade(std::size_t fileiras) {
    const auto n = static_cast<float>(std::max<std::size_t>(1, fileiras));
    return n * kAlturaItem + (n - 1.0F) * kVaoFileiras;
  }

  void pintarQuadro(Flex& quadro, bool escolhido, bool sobre) {
    quadro.setFill(escolhido ? e::escolhido() : (sobre ? e::degrauAlto() : e::degrau()));
    quadro.setBorder(escolhido ? e::escolhidoFio() : e::fio(), Style::borderWidth);
  }

} // namespace

GradeApps::GradeApps(ConfigService* config, CompositorPlatform* platform) : m_apps(config, platform) {
  m_apps.initialize();
}

std::size_t GradeApps::contarApps() const { return m_apps.query("").size(); }

float GradeApps::preferredWidth() const {
  return scaled(kLarguraGrade + (kRespiro + Style::panelPadding) * 2.0F);
}

float GradeApps::preferredHeight() const {
  const std::size_t fileiras = std::min(kFileirasVisiveis, (contarApps() + kColunas - 1) / kColunas);
  return std::ceil(
      scaled(alturaGrade(fileiras) + kAlturaBusca + kDepoisBusca + (kRespiro + Style::panelPadding) * 2.0F)
  );
}

InputArea* GradeApps::initialFocusArea() const { return m_entrada != nullptr ? m_entrada->inputArea() : nullptr; }

void GradeApps::create() {
  const float s = contentScale();
  auto raiz = ui::column({.out = &m_raiz, .align = FlexAlign::Center, .gap = kDepoisBusca * s, .padding = kRespiro * s});

  raiz->addChild(
      ui::row(
          {.align = FlexAlign::Center,
           .gap = Style::spaceMd * s,
           .paddingH = Style::spaceLg * s,
           .fill = e::degrau(),
           .radius = kAlturaBusca * 0.5F * s,
           .border = e::fio(),
           .borderWidth = Style::borderWidth,
           .width = kLarguraBusca * s,
           .height = kAlturaBusca * s},
          ui::glyph({.glyph = "search", .glyphSize = Style::fontSizeTitle * s, .color = e::tintaApagada()}),
          ui::input({
              .out = &m_entrada,
              .placeholder = i18n::tr("launcher.search-placeholder"),
              .fontSize = Style::fontSizeBody * s,
              .controlHeight = kAlturaBusca * s,
              .horizontalPadding = 0.0F,
              .frameVisible = false,
              .flexGrow = 1.0F,
              .onChange =
                  [this](const std::string& texto) {
                    m_busca = texto;
                    m_gradeSuja = true;
                    PanelManager::instance().refresh();
                  },
              .onSubmit =
                  [this](const std::string&) {
                    if (m_temEscolha) {
                      abrir(m_escolhido);
                    }
                  },
              .onKeyEvent = [this](std::uint32_t sym, std::uint32_t modifiers) { return tecla(sym, modifiers); },
          })
      )
  );

  raiz->addChild(
      ui::scrollView({
          .out = &m_rolagem,
          .contentScale = s,
          .scrollbarVisible = false,
          .viewportPaddingH = 0.0F,
          .viewportPaddingV = 0.0F,
          .width = kLarguraGrade * s,
          .configure =
              [s](ScrollView& rolagem) {
                // whole rows, so an icon never stays cut in half
                rolagem.setMinScrollWheelStep((kAlturaItem + kVaoFileiras) * s);
                rolagem.content()->setAlign(FlexAlign::Center);
                rolagem.content()->setGap(kVaoFileiras * s);
              },
      })
  );
  setRoot(std::move(raiz));
}

void GradeApps::onOpen(std::string_view /*context*/) {
  refreshDesktopEntriesIfSourcesChanged();
  m_icones.invalidateMissingCache();
  m_busca.clear();
  m_gradeSuja = true;
  m_entradaPendente = true;
}

void GradeApps::onClose() {
  pararEntrada();
  m_itens.clear();
  m_linhas.clear();
  m_raiz = nullptr;
  m_entrada = nullptr;
  m_rolagem = nullptr;
  m_temEscolha = false;
  clearReleasedRoot();
}

void GradeApps::onIconThemeChanged() {
  m_gradeSuja = true;
  PanelManager::instance().refresh();
}

void GradeApps::refazerGrade() {
  m_gradeSuja = false;
  if (m_rolagem == nullptr) {
    return;
  }
  const float s = contentScale();
  Flex* conteudo = m_rolagem->content();
  pararEntrada();
  for (Flex* linha : m_linhas) {
    if (m_animations != nullptr) {
      m_animations->cancelForOwner(linha);
    }
    (void)conteudo->removeChild(linha);
  }
  m_linhas.clear();
  m_itens.clear();

  auto achados = m_apps.query(m_busca);
  std::erase_if(achados, [](const LauncherResult& r) { return !r.desktopActionId.empty(); });
  // their search is fuzzy: "al" brought 31 apps. When some name has the typed text, only those stay; otherwise all do,
  // which is what saves a typo
  if (!m_busca.empty()) {
    const std::string texto = StringUtils::normalizeForSearch(m_busca);
    const auto semNome = [&texto](const LauncherResult& r) { return !StringUtils::normalizeForSearch(r.title).contains(texto); };
    if (!std::ranges::all_of(achados, semNome)) {
      std::erase_if(achados, semNome);
    }
  }
  m_itens.reserve(achados.size());

  const int alvo = static_cast<int>(std::round(kIcone * s));
  Flex* linha = nullptr;
  for (std::size_t i = 0; i < achados.size(); ++i) {
    if (i % kColunas == 0) {
      auto nova = ui::row({.align = FlexAlign::Start, .gap = kVaoColunas * s});
      linha = nova.get();
      conteudo->addChild(std::move(nova));
      m_linhas.push_back(linha);
    }
    Item item{.app = std::move(achados[i])};
    item.linha = linha;

    auto imagem = std::make_unique<Image>();
    imagem->setSize(kIcone * s, kIcone * s);
    imagem->setFit(ImageFit::Contain);
    item.imagem = imagem.get();
    item.caminho = m_icones.resolve(item.app.iconName, alvo);
    if (item.caminho.empty()) {
      item.caminho = m_icones.resolve(kIconePadrao, alvo);
    }

    auto quadro = ui::row(
        {.out = &item.quadro,
         .align = FlexAlign::Center,
         .justify = FlexJustify::Center,
         .radius = kRaioQuadro * s,
         .width = kQuadro * s,
         .height = kQuadro * s},
        std::move(imagem)
    );
    pintarQuadro(*item.quadro, false, false);

    auto corpo = ui::column(
        {.out = &item.corpo,
         .align = FlexAlign::Center,
         .gap = kVaoNome * s,
         .width = kLarguraItem * s,
         .height = kAlturaItem * s},
        std::move(quadro),
        ui::label({
            .text = item.app.title,
            .fontSize = Style::fontSizeBody * s,
            .color = e::tinta(),
            .maxWidth = kLarguraItem * s,
            .maxLines = 2,
            .textAlign = TextAlign::Center,
        })
    );

    linha->addChild(
        ui::inputArea(
            {
                .width = kLarguraItem * s,
                .height = kAlturaItem * s,
                .onEnter = [this, i](const InputArea::PointerData&) { pintar(i, true); },
                .onLeave =
                    [this, i] {
                      pintar(i, false);
                      if (i < m_itens.size()) {
                        apertar(m_itens[i].quadro, false);
                      }
                    },
                .onPress =
                    [this, i](const InputArea::PointerData& dados) {
                      if (i < m_itens.size()) {
                        apertar(m_itens[i].quadro, dados.pressed);
                      }
                    },
                .onClick = [this, i](const InputArea::PointerData&) { abrir(i); },
            },
            std::move(corpo)
        )
    );
    m_itens.push_back(std::move(item));
  }

  if (m_itens.empty()) {
    auto vazio = ui::row(
        {.align = FlexAlign::Center, .justify = FlexJustify::Center, .height = kAlturaItem * s},
        ui::label({
            .text = i18n::tr("launcher.empty.no-results"),
            .fontSize = Style::fontSizeBody * s,
            .color = e::tintaCalma(),
        })
    );
    m_linhas.push_back(vazio.get());
    conteudo->addChild(std::move(vazio));
  }

  // typing marks the first result, which is what Enter opens; with no search nothing is marked
  m_temEscolha = false;
  if (!m_busca.empty() && !m_itens.empty()) {
    escolher(0);
  }
  m_rolagem->setScrollOffset(0.0F);
}

void GradeApps::animarEntrada() {
  if (m_animations == nullptr) {
    return;
  }
  for (std::size_t i = 0; i < m_linhas.size(); ++i) {
    Flex* linha = m_linhas[i];
    const float espera = static_cast<float>(std::min<std::size_t>(i, kFileirasVisiveis)) * kPassoFileiraMs;
    const float total = espera + static_cast<float>(Style::animNormal);
    linha->setOpacity(0.0F);
    m_entradaIds.push_back(m_animations->animate(
        0.0F, total, total, Easing::Linear,
        [linha, espera](float ms) {
          linha->setOpacity(
              applyEasing(
                  Easing::EaseOutCubic, std::clamp((ms - espera) / static_cast<float>(Style::animNormal), 0.0F, 1.0F)
              )
          );
        },
        [linha] { linha->setOpacity(1.0F); }, linha
    ));
  }
}

void GradeApps::pararEntrada() {
  if (m_animations != nullptr) {
    for (const auto id : m_entradaIds) {
      m_animations->cancel(id);
    }
  }
  m_entradaIds.clear();
}

void GradeApps::pintar(std::size_t indice, bool sobre) {
  if (indice < m_itens.size()) {
    pintarQuadro(*m_itens[indice].quadro, m_temEscolha && indice == m_escolhido, sobre);
  }
}

void GradeApps::apertar(Flex* quadro, bool baixo) {
  if (quadro != nullptr) {
    quadro->setScale(baixo ? 0.96F : 1.0F);
  }
}

void GradeApps::escolher(std::size_t indice) {
  if (indice >= m_itens.size()) {
    return;
  }
  const std::size_t anterior = m_escolhido;
  const bool tinha = m_temEscolha;
  m_escolhido = indice;
  m_temEscolha = true;
  if (tinha) {
    pintar(anterior, false);
  }
  pintar(indice, false);
  if (m_rolagem != nullptr) {
    m_rolagem->requestScrollIntoView(m_itens[indice].linha);
  }
}

bool GradeApps::tecla(std::uint32_t sym, std::uint32_t modifiers) {
  std::ptrdiff_t passo = 0;
  if (KeybindMatcher::matches(KeybindAction::Down, sym, modifiers)) {
    passo = static_cast<std::ptrdiff_t>(kColunas);
  } else if (KeybindMatcher::matches(KeybindAction::Up, sym, modifiers)) {
    passo = -static_cast<std::ptrdiff_t>(kColunas);
  } else if (KeybindMatcher::matches(KeybindAction::Right, sym, modifiers)) {
    passo = 1;
  } else if (KeybindMatcher::matches(KeybindAction::Left, sym, modifiers)) {
    passo = -1;
  }
  if (passo == 0 || m_itens.empty()) {
    return false;
  }
  if (!m_temEscolha) {
    escolher(0);
  } else {
    const auto ultimo = static_cast<std::ptrdiff_t>(m_itens.size()) - 1;
    const auto atual = static_cast<std::ptrdiff_t>(m_escolhido);
    std::ptrdiff_t destino = atual + passo;
    if (destino < 0) {
      destino = atual;
    } else if (destino > ultimo) {
      // down into a shorter last row lands on its last app
      destino = atual / static_cast<std::ptrdiff_t>(kColunas) < ultimo / static_cast<std::ptrdiff_t>(kColunas) ? ultimo
                                                                                                             : atual;
    }
    escolher(static_cast<std::size_t>(destino));
  }
  PanelManager::instance().requestLayout();
  return true;
}

void GradeApps::abrir(std::size_t indice) {
  if (indice >= m_itens.size()) {
    return;
  }
  DeferredCall::callLater([this, app = m_itens[indice].app] {
    if (!m_apps.activate(app)) {
      return;
    }
    if (m_onAppLaunch) {
      m_onAppLaunch();
    }
    PanelManager::instance().closePanelById("apps");
  });
}

void GradeApps::doLayout(Renderer& renderer, float width, float height) {
  if (m_raiz == nullptr || m_rolagem == nullptr) {
    return;
  }
  const float s = contentScale();
  // whole rows only, also when the screen gives less height than asked for
  const float livre = height - (kAlturaBusca + kDepoisBusca + kRespiro * 2.0F) * s;
  const float passo = (kAlturaItem + kVaoFileiras) * s;
  const auto fileiras = static_cast<std::size_t>(std::max(1.0F, std::floor((livre + kVaoFileiras * s + 1.0F) / passo)));
  m_rolagem->setSize(kLarguraGrade * s, std::min(alturaGrade(fileiras) * s, std::max(livre, kAlturaItem * s)));
  m_raiz->setSize(width, height);
  m_raiz->layout(renderer);
}

void GradeApps::doUpdate(Renderer& renderer) {
  if (m_raiz == nullptr) {
    return;
  }
  if (m_gradeSuja) {
    refazerGrade();
    if (m_entradaPendente) {
      animarEntrada();
    }
    m_entradaPendente = false;
  }
  for (Item& item : m_itens) {
    if (!item.pronto && !item.caminho.empty()) {
      (void)item.imagem->setSourceFile(
          renderer, item.caminho,
          {.targetSize = static_cast<int>(std::round(kIcone * contentScale())), .mipmap = true}
      );
      item.pronto = true;
    }
  }
}
