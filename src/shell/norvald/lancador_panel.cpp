#include "shell/norvald/ilha_controle.h"
#include "shell/norvald/lancador_panel.h"

#include "config/config_service.h"
#include "core/deferred_call.h"
#include "core/input/key_symbols.h"
#include "launcher/app_provider.h"
#include "launcher/launcher_provider.h"
#include "launcher/math_provider.h"
#include "launcher/motor_provider.h"
#include "system/desktop_entry.h"
#include "shell/norvald/efeito_toque.h"
#include "shell/norvald/norvald_estilo.h"
#include "render/animation/animation_manager.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"
#include "ui/controls/image.h"
#include "ui/controls/input.h"
#include "ui/controls/label.h"
#include "ui/controls/separator.h"
#include "ui/controls/scroll_view.h"

#include <algorithm>
#include <filesystem>

namespace e = norvald::estilo;

namespace {

  constexpr std::size_t kMaxApps = 8;
  constexpr std::size_t kMaxDocs = 8;
  constexpr float kAlturaLinha = 48.0F; // .item: 32 de ícone + 2 × 8 de padding
  constexpr float kAlturaGrupo = 23.0F; // .grupo: 11 px com 8/4 de padding
  constexpr float kMaxLista = 0.52F * 1080.0F; // #res: max-height 52vh

  // v4: a linha escolhida leva o cobre a .16 (era o destaque do papel de parede)
  ColorSpec selecionado() { return norvald::estilo::cobre(0.16F); }

  void fechar() { DeferredCall::callLater([] { PanelManager::instance().closePanelById("lancador"); }); }

} // namespace

NorvaldLancadorPanel::NorvaldLancadorPanel(ControlCenterServices services) : m_svc(services) {
  m_apps = std::make_unique<AppProvider>(m_svc.config, m_svc.platform);
  m_motor = std::make_unique<MotorProvider>(m_svc.httpClient);
  m_conta = std::make_unique<MathProvider>(m_svc.clipboard, m_svc.config, m_svc.httpClient);
  for (auto* p : {m_apps.get(), m_motor.get(), m_conta.get()}) {
    p->initialize();
    // a busca do motor e o câmbio da conta chegam depois: refaz a lista quando chegarem
    p->setResultsChangedCallback([this] {
      if (m_raiz != nullptr) {
        buscar(); // remonta os grupos com o que chegou (o provedor devolve o cache da mesma busca, sem nova ida)
      }
    });
  }
}

NorvaldLancadorPanel::~NorvaldLancadorPanel() = default;

InputArea* NorvaldLancadorPanel::initialFocusArea() const {
  return m_entrada != nullptr ? m_entrada->inputArea() : nullptr;
}

void NorvaldLancadorPanel::create() {
  const float s = contentScale();
  auto raiz = ui::column({.out = &m_raiz, .align = FlexAlign::Stretch, .gap = 0.0F});

  // .busca: lupa 20, campo de 17 px sem moldura, "Esc" à direita, linha embaixo
  raiz->addChild(ui::row(
      {.out = &m_buscaCampo, .align = FlexAlign::Center, .gap = e::e3 * s, .paddingV = e::e3 * s,
       .paddingH = e::e5 * s},
      ui::glyph({.glyph = "search", .glyphSize = e::iLista * s, .color = e::tinta2()}),
      ui::input({.out = &m_entrada,
                 .placeholder = "Apps, documentos, trechos…",
                 .fontSize = e::tTitulo * s,
                 .controlHeight = 34 * s,
                 .frameVisible = false,
                 .flexGrow = 1.0F,
                 .onChange = [this](const std::string& texto) {
                   m_busca = texto;
                   m_sel = 0;
                   buscar();
                 },
                 .onSubmit = [this](const std::string&) { abrir(m_sel); },
                 .onKeyEvent = [this](std::uint32_t sym, std::uint32_t /*mods*/) {
                   if (KeySymbol::isDown(sym)) {
                     mover(1);
                     return true;
                   }
                   if (KeySymbol::isUp(sym)) {
                     mover(-1);
                     return true;
                   }
                   return false;
                 }}),
      ui::label({.text = "Esc", .fontSize = e::tLegenda * s, .color = e::tinta3()})
  ));
  // v4 (atlas 9): ao focar a busca, um anel de cobre acende e se apaga uma vez
  if (m_entrada != nullptr) {
    m_entrada->setOnFocusGain([this] {
      norvald::efeito::anel(m_animations, m_buscaCampo, [this] {
        if (m_buscaCampo != nullptr) {
          m_buscaCampo->setBorder(e::transparente(), 0.0F);
        }
      });
    });
  }
  raiz->addChild(ui::separator({.color = e::linha(), .thickness = 1.0F, .spacing = 0.0F}));

  // #res: lista com rolagem (até 52% da tela) e 8 px de folga
  raiz->addChild(ui::scrollView({.out = &m_rolagem, .scrollbarVisible = true}));

  // .atalhos: linha em cima, 11 px, a tecla em tinta2
  auto atalhos = ui::row({.align = FlexAlign::Center, .gap = e::e4 * s, .paddingV = e::e3 * s, .paddingH = e::e5 * s});
  for (auto [tecla, oque] : {std::pair{"↑↓", "escolher"}, {"↵", "abrir"}}) {
    atalhos->addChild(ui::row({.gap = e::e1 * s},
                              ui::label({.text = tecla, .fontSize = e::tLegenda * s,
                                         .color = e::tinta2()}),
                              ui::label({.text = oque, .fontSize = e::tLegenda * s, .color = e::tinta3()})));
  }
  raiz->addChild(ui::separator({.color = e::linha(), .thickness = 1.0F, .spacing = 0.0F}));
  raiz->addChild(std::move(atalhos));

  auto area = ui::inputArea({.out = &m_area});
  area->addChild(std::move(raiz));

  m_suja = true;
  setRoot(std::move(area));
}

void NorvaldLancadorPanel::buscar() {
  m_grupos.clear();
  const std::string q = m_busca;

  auto junta = [](LauncherProvider* p, std::vector<LauncherResult> rs, std::size_t max) {
    std::ranges::stable_sort(rs, [](const LauncherResult& a, const LauncherResult& b) { return a.score > b.score; });
    std::vector<Item> out;
    for (auto& r : rs) {
      if (out.size() >= max) {
        break;
      }
      out.push_back(Item{.provedor = p, .resultado = std::make_unique<LauncherResult>(std::move(r))});
    }
    return out;
  };

  auto apps = m_apps->query(q);
  if (q.empty() && m_svc.config != nullptr) {
    // 14/12, ele: "tadinho do meu launcher, ficou tão pobrezinho": abria em ordem alfabética ("Analisador de uso de
    // disco" primeiro). Busca vazia mostra os apps do dock na ordem dele, como o protótipo abre com os nossos apps.
    const auto& fixos = m_svc.config->config().dock.pinned;
    auto posicao = [&fixos](const LauncherResult& r) -> int {
      const std::string nome = std::filesystem::path(r.desktopEntryPath).stem().string();
      const auto it = std::ranges::find(fixos, nome);
      return it == fixos.end() ? 1000 : static_cast<int>(it - fixos.begin());
    };
    for (auto& r : apps) {
      r.score = 1000.0 - posicao(r);
    }
  }
  // 18/12: sem "=" nem "/m"; a conta aparece sozinha quando o texto parece conta (o provedor decide) e os documentos
  // do motor entram em toda busca com texto.
  if (!q.empty()) {
    m_grupos.emplace_back("Calculadora", junta(m_conta.get(), m_conta->query(q), 3));
  }
  m_grupos.emplace_back("Apps", junta(m_apps.get(), std::move(apps), kMaxApps));
  if (!q.empty()) {
    m_grupos.emplace_back("Documentos", junta(m_motor.get(), m_motor->query(q), kMaxDocs));
  }
  std::erase_if(m_grupos, [](const auto& g) { return g.second.empty(); });
  m_suja = true;
  PanelManager::instance().refreshPanel("lancador");
}

void NorvaldLancadorPanel::refazerLista() {
  if (m_rolagem == nullptr) {
    return;
  }
  const float s = contentScale();
  Flex* lista = m_rolagem->content();
  lista->clearChildren();
  lista->setAlign(FlexAlign::Stretch);
  lista->setGap(0.0F);
  lista->setPadding(e::e2 * s);
  m_ordem.clear();
  m_linhas.clear();
  m_imagens.clear();

  float altura = 16.0F;
  for (const auto& [nome, itens] : m_grupos) {
    lista->addChild(ui::row({.paddingV = e::e1 * s, .paddingH = e::e3 * s},
                            ui::label({.text = nome, .fontSize = e::tLegenda * s, .color = e::tinta3()})));
    altura += kAlturaGrupo;
    for (const auto& item : itens) {
      const std::size_t i = m_ordem.size();
      m_ordem.push_back(&item);
      const LauncherResult& r = *item.resultado;

      // .item .ico: quadro de 30, raio 9, fundo .08; ícone do app ou o glifo do provedor
      auto ico = ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center,
                          .fill = e::porModo(e::rgb(0xe2eeda, 0.10F), e::rgb(e::kLinhaClara, 0.06F)), .radius = 10 * s,
                          .border = e::porModo(e::rgb(0xffffff, 0.08F), e::rgb(e::kLinhaClara, 0.14F)), .borderWidth = 1.0F, .width = 32 * s,
                          .height = 32 * s});
      if (r.appIcon && !r.iconName.empty()) {
        auto img = std::make_unique<Image>();
        img->setFrameSize(24 * s, 24 * s);
        img->setFit(ImageFit::Contain);
        m_imagens.push_back({.imagem = img.get(), .caminho = m_icones.resolve(r.iconName, static_cast<int>(24 * s))});
        ico->addChild(std::move(img));
      } else {
        ico->addChild(ui::glyph({.glyph = r.glyphName.empty() ? std::string("file-text") : r.glyphName,
                                 .glyphSize = e::iBotao * s, .color = e::tinta2()}));
      }

      std::string sub = item.provedor == m_apps.get() ? std::string("app") : r.subtitle;
      auto texto = ui::column({.align = FlexAlign::Stretch, .gap = 0.0F, .flexGrow = 1.0F},
                              ui::label({.text = r.title, .fontSize = e::tCorpo * s, .color = e::tinta(), .maxLines = 1}));
      if (!sub.empty()) {
        texto->addChild(ui::label({.text = sub, .fontSize = e::tLegenda * s, .color = e::tinta3(), .maxLines = 1}));
      }

      Flex* linha = nullptr;
      auto conteudo = ui::row({.out = &linha, .align = FlexAlign::Center, .gap = e::e3 * s, .paddingV = e::e2 * s,
                               .paddingH = e::e3 * s, .radius = e::raioCartao * s}, // 22 do painel − 8 da lista
                              std::move(ico), std::move(texto));
      m_linhas.push_back(linha);
      lista->addChild(ui::inputArea({.height = kAlturaLinha * s,
                                     .onEnter = [this, i](const InputArea::PointerData&) {
                                       m_sel = i;
                                       m_suja = false;
                                       for (std::size_t k = 0; k < m_linhas.size(); ++k) {
                                         m_linhas[k]->setFill(k == m_sel ? selecionado()
                                                                         : e::transparente());
                                       }
                                     },
                                     .onClick = [this, i](const InputArea::PointerData&) { abrir(i); }},
                                    std::move(conteudo)));
      altura += kAlturaLinha;
    }
  }
  if (m_ordem.empty() && !m_busca.empty()) {
    lista->addChild(ui::row({.paddingV = e::e4 * s, .paddingH = e::e3 * s},
                            ui::label({.text = "Nada com esse nome.", .fontSize = e::tCorpo * s, .color = e::tinta3()})));
    altura += 44.0F;
  }
  m_sel = std::min(m_sel, m_ordem.empty() ? std::size_t{0} : m_ordem.size() - 1);
  for (std::size_t k = 0; k < m_linhas.size(); ++k) {
    m_linhas[k]->setFill(k == m_sel ? selecionado() : e::transparente());
  }
  // a lista cresce com o conteúdo até 52% da tela; depois rola
  const float h = std::min(altura, kMaxLista) * s;
  m_rolagem->setMinHeight(h);
  m_rolagem->setMaxHeight(h);
  m_suja = false;
}

void NorvaldLancadorPanel::mover(int passo) {
  if (m_ordem.empty()) {
    return;
  }
  const int ultimo = static_cast<int>(m_ordem.size()) - 1;
  m_sel = static_cast<std::size_t>(std::clamp(static_cast<int>(m_sel) + passo, 0, ultimo));
  for (std::size_t k = 0; k < m_linhas.size(); ++k) {
    m_linhas[k]->setFill(k == m_sel ? selecionado() : e::transparente());
  }
  PanelManager::instance().refreshPanel("lancador");
}

void NorvaldLancadorPanel::abrir(std::size_t indice) {
  if (indice >= m_ordem.size()) {
    return;
  }
  const Item* item = m_ordem[indice];
  LauncherProvider* p = item->provedor;
  LauncherResult r = *item->resultado;
  fechar();
  DeferredCall::callLater([p, r] { (void)p->activate(r); });
}

void NorvaldLancadorPanel::onOpen(std::string_view context) {
  refreshDesktopEntriesIfSourcesChanged();
  m_busca = std::string(context);
  m_sel = 0;
  for (auto* p : {m_apps.get(), m_motor.get(), m_conta.get()}) {
    p->onLauncherOpened();
  }
  buscar();
  // v4: busca, lista e rodapé chegam em ondas curtas (40 ms) depois do vidro
  if (m_animations != nullptr) {
    m_animations->cancel(m_cascataId);
  }
  m_cascataId = norvald::efeito::cascata(m_animations, m_raiz, contentScale());
  norvald::IlhaControle::instancia().buscaAberta();
}

void NorvaldLancadorPanel::onClose() {
  norvald::IlhaControle::instancia().buscaFechada();
  if (m_animations != nullptr) {
    m_animations->cancel(m_cascataId);
  }
  m_cascataId = 0;
  m_buscaCampo = nullptr;
  for (auto* p : {m_apps.get(), m_motor.get(), m_conta.get()}) {
    p->reset();
  }
  m_raiz = nullptr;
  m_area = nullptr;
  m_entrada = nullptr;
  m_rolagem = nullptr;
  m_linhas.clear();
  m_imagens.clear();
  m_ordem.clear();
  m_grupos.clear();
  clearReleasedRoot();
}

float NorvaldLancadorPanel::measureContentHeight(Renderer& renderer, float contentWidth) {
  if (m_raiz == nullptr) {
    return 0.0F;
  }
  if (m_suja) {
    refazerLista();
  }
  m_raiz->setSize(contentWidth, 0.0F);
  LayoutConstraints c;
  c.setExactWidth(contentWidth);
  return m_raiz->measure(renderer, c).height;
}

void NorvaldLancadorPanel::doLayout(Renderer& renderer, float width, float height) {
  if (m_raiz == nullptr) {
    return;
  }
  if (m_area != nullptr) {
    m_area->setSize(width, height);
  }
  m_raiz->setSize(width, height);
  m_raiz->layout(renderer);
}

void NorvaldLancadorPanel::doUpdate(Renderer& renderer) {
  if (m_raiz == nullptr) {
    return;
  }
  if (m_suja) {
    refazerLista();
  }
  for (auto& icone : m_imagens) {
    if (!icone.pronto && icone.imagem != nullptr && !icone.caminho.empty()) {
      icone.pronto = icone.imagem->setSourceFile(renderer, icone.caminho,
                                                 {.targetSize = static_cast<int>(24 * contentScale()), .mipmap = true});
    }
  }
}
