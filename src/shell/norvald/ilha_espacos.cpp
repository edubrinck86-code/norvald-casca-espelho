#include "shell/norvald/ilha_espacos.h"

#include "compositors/compositor_platform.h"
#include "config/config_service.h"
#include "render/core/renderer.h"
#include "render/core/texture_manager.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"
#include "ui/controls/box.h"
#include "ui/controls/image.h"
#include "ui/norvald_estilo.h"
#include "ui/norvald_relevo.h"
#include "ui/style.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <numbers>
#include <unordered_map>
#include <utility>

namespace e = norvald::estilo;
namespace r = norvald::relevo;

namespace norvald::ilha {

  namespace {
    constexpr float kPoco = 126.0F;
    constexpr float kMiniLargura = 136.0F; // a proporção da tela, 16:9
    constexpr float kMiniAltura = 76.0F;
    constexpr float kCantoMini = 15.0F;
    constexpr float kMargem = 6.0F; // da miniatura até a borda da placa
    constexpr float kNome = 30.0F;
    constexpr float kVaoPlacas = 6.0F;
    constexpr float kRedondo = 38.0F;
    constexpr float kLosango = 7.0F;
    constexpr int kCabemInteiras = 5; // daí em diante a miniatura estreita para caberem todas
    constexpr float kLonge = 0.72F;   // a miniatura dos espaços que não estão abertos

    bool soNumero(const std::string& nome) {
      return !nome.empty() && std::ranges::all_of(nome, [](unsigned char c) { return std::isdigit(c) != 0; });
    }

    std::unique_ptr<Button> placaVazia(Button** out, float larguraMini, float s, std::function<void()> aoClicar) {
      return ui::button({
          .out = out,
          .minWidth = larguraMini + 2.0F * kMargem * s,
          .maxWidth = larguraMini + 2.0F * kMargem * s,
          .padding = 0.0F,
          .gap = 0.0F,
          .radius = 21.0F * s,
          .onClick = std::move(aoClicar),
          .configure =
              [s](Button& b) {
                b.setRelevo(Button::Relevo::Placa);
                b.setDirection(FlexDirection::Vertical);
                b.setAlign(FlexAlign::Center);
                b.setPadding(kMargem * s, kMargem * s, 0.0F, kMargem * s);
              },
      });
    }

    std::unique_ptr<Flex> caixaDaMini(Flex** out, float larguraMini, float s) {
      auto f = ui::row({
          .out = out,
          .align = FlexAlign::Center,
          .justify = FlexJustify::Center,
          .minWidth = larguraMini,
          .minHeight = kMiniAltura * s,
          .maxWidth = larguraMini,
          .maxHeight = kMiniAltura * s,
          .clipChildren = true,
      });
      r::poco(*f, kCantoMini * s, 0.7F);
      f->setHitTestVisible(false);
      return f;
    }
  } // namespace

  LugarDaJanela lugarNaTela(const Retangulo& j, const Retangulo& tela) noexcept {
    if (tela.largura <= 0.0F || tela.altura <= 0.0F || j.largura <= 0.0F || j.altura <= 0.0F) {
      return {};
    }
    const bool fora = j.x >= tela.x + tela.largura || j.y >= tela.y + tela.altura || j.x + j.largura <= tela.x
        || j.y + j.altura <= tela.y;
    if (fora) {
      return {};
    }
    return {
        .x = (j.x - tela.x) / tela.largura,
        .y = (j.y - tela.y) / tela.altura,
        .largura = j.largura / tela.largura,
        .altura = j.altura / tela.altura,
    };
  }

  std::string romano(int numero) {
    if (numero < 1 || numero > 39) {
      return {};
    }
    static constexpr std::array<const char*, 10> kUnidade = {"", "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX"};
    return std::string(static_cast<std::size_t>(numero / 10), 'X') + kUnidade[static_cast<std::size_t>(numero % 10)];
  }

  Espacos::Espacos(CompositorPlatform& plataforma, ConfigService* config)
      : m_plataforma(plataforma), m_config(config),
        m_fotos(plataforma, [] { PanelManager::instance().refresh(); }) {}
  Espacos::~Espacos() = default;

  wl_output* Espacos::saida() const {
    wl_output* o = PanelManager::instance().attachedPanelOutput();
    return o != nullptr ? o : m_plataforma.preferredInteractiveOutput();
  }

  void Espacos::ir(const std::string& id) const {
    if (wl_output* o = saida(); o != nullptr) {
      m_plataforma.activateWorkspace(o, id);
    } else {
      m_plataforma.activateWorkspace(id);
    }
  }

  std::unique_ptr<Flex> Espacos::criar(float s) {
    m_escala = s;
    auto f = ui::row({
        .out = &m_poco,
        .align = FlexAlign::Stretch,
        .gap = kVaoPlacas * s,
        .padding = 7.0F * s,
        .minHeight = kPoco * s,
        .maxHeight = kPoco * s,
        .flexGrow = 1.0F,
    });
    r::poco(*f, 28.0F * s);
    m_fotos.abrir();
    return f;
  }

  Espacos::Placa Espacos::novaPlaca(const std::string& id, float larguraMini) {
    const float s = m_escala;
    Placa p{.id = id};
    auto botao = placaVazia(&p.botao, larguraMini, s, [this, id] { ir(id); });
    auto mini = caixaDaMini(&p.mini, larguraMini, s);
    mini->addChild(ui::image({
        .out = &p.papel,
        .fit = ImageFit::Cover,
        .radius = kCantoMini * s,
        .width = larguraMini,
        .height = kMiniAltura * s,
        .participatesInLayout = false,
    }));
    mini->addChild(ui::box({
        .out = &p.aro,
        .fill = clearColorSpec(),
        .border = colorSpecFromRole(ColorRole::Primary),
        .borderWidth = 1.5F * s,
        .radius = kCantoMini * s,
        .width = larguraMini,
        .height = kMiniAltura * s,
        .participatesInLayout = false,
    }));
    p.aro->setZIndex(100);
    p.aro->setHitTestVisible(false);
    botao->addChild(std::move(mini));

    const auto letra = [](Label& l) {
      l.setFontFamily(std::string(e::kLetraTitulo));
      l.setHitTestVisible(false);
    };
    botao->addChild(ui::row(
        {.align = FlexAlign::Center,
         .justify = FlexJustify::Center,
         .gap = 8.0F * s,
         .minHeight = kNome * s,
         .maxHeight = kNome * s},
        ui::label({.out = &p.numero, .fontSize = 13.0F * s, .maxLines = 1, .configure = letra}),
        ui::label({
            .out = &p.nome,
            .fontSize = 15.0F * s,
            .maxWidth = larguraMini - 34.0F * s,
            .maxLines = 1,
            .configure = letra,
        })
    ));
    botao->setOnEnter([m = p.mini] {
      m->setOpacity(1.0F);
      PanelManager::instance().requestRedraw();
    });
    botao->setOnLeave([m = p.mini, b = p.botao] {
      m->setOpacity(b->selected() ? 1.0F : kLonge);
      PanelManager::instance().requestRedraw();
    });
    m_poco->addChild(std::move(botao));
    return p;
  }

  void Espacos::vestir(Placa& p, const Workspace& w, int numero) {
    const bool semNome = w.name.empty() || soNumero(w.name);
    p.numero->setText(romano(numero));
    p.nome->setText(semNome ? std::string{} : w.name);
    p.nome->setVisible(!semNome);
    // o que pede atenção fica vermelho, como na barra deles
    p.numero->setColor(
        w.urgent       ? colorSpecFromRole(ColorRole::Error)
            : w.active ? colorSpecFromRole(ColorRole::Primary)
                       : e::tintaCalma()
    );
    p.nome->setColor(w.active ? e::tinta() : e::tintaCalma());
    p.botao->setSelected(w.active);
    p.aro->setVisible(w.active);
    p.mini->setOpacity(w.active || p.botao->hovered() ? 1.0F : kLonge);
    if (w.active) {
      m_aberto = p.botao;
    }
  }

  void Espacos::porJanelas(Placa& p, std::vector<Janela> janelas) {
    if (p.janelas == janelas) {
      return;
    }
    for (const auto& q : p.quadros) {
      p.mini->removeChild(q.imagem);
    }
    p.quadros.clear();
    p.janelas = std::move(janelas);
    const float larg = m_larguraMini;
    const float alt = kMiniAltura * m_escala;
    int ordem = 0;
    for (const auto& j : p.janelas) {
      Quadro q{.janela = j.id};
      const float l = std::max(4.0F, j.lugar.largura * larg);
      const float a = std::max(4.0F, j.lugar.altura * alt);
      // a que enche a tela acompanha o canto da miniatura
      const bool cheia = j.lugar.largura > 0.9F && j.lugar.altura > 0.8F;
      p.mini->addChild(ui::image({
          .out = &q.imagem,
          .fit = ImageFit::Stretch,
          .radius = (cheia ? 11.0F : 4.0F) * m_escala,
          .width = l,
          .height = a,
          .participatesInLayout = false,
      }));
      q.imagem->setPosition(j.lugar.x * larg, j.lugar.y * alt);
      q.imagem->setZIndex(++ordem);
      q.imagem->setVisible(false);
      p.quadros.push_back(std::move(q));
    }
  }

  void Espacos::refazer(const std::vector<Workspace>& lista, const std::string& novo) {
    const float s = m_escala;
    while (!m_poco->children().empty()) {
      m_poco->removeChild(m_poco->children().front().get());
    }
    m_placas.clear();
    m_aberto = nullptr;
    m_novo = novo;

    const auto quantas = static_cast<int>(lista.size()) + (novo.empty() ? 0 : 1);
    m_larguraMini = kMiniLargura * s;
    if (quantas > kCabemInteiras) {
      const float cabe = static_cast<float>(kCabemInteiras) * (kMiniLargura + 2.0F * kMargem + kVaoPlacas);
      m_larguraMini = std::max(28.0F, cabe / static_cast<float>(quantas) - 2.0F * kMargem - kVaoPlacas) * s;
    }
    for (const auto& w : lista) {
      m_placas.push_back(novaPlaca(w.id, m_larguraMini));
    }

    if (!novo.empty()) {
      auto botao = placaVazia(nullptr, m_larguraMini, s, [this, novo] { ir(novo); });
      botao->setTooltip("Novo espaço");
      auto mini = caixaDaMini(nullptr, m_larguraMini, s);
      mini->addChild(ui::glyph({.glyph = "plus", .glyphSize = 16.0F * s, .color = e::tintaCalma()}));
      botao->addChild(std::move(mini));
      botao->addChild(ui::row(
          {.align = FlexAlign::Center,
           .justify = FlexJustify::Center,
           .minHeight = kNome * s,
           .maxHeight = kNome * s},
          ui::label({
              .text = "Novo",
              .fontSize = 15.0F * s,
              .color = e::tintaCalma(),
              .maxLines = 1,
              .configure = [](Label& l) { l.setFontFamily(std::string(e::kLetraTitulo)); },
          })
      ));
      m_poco->addChild(std::move(botao));
    }
    m_poco->addChild(ui::row({.flexGrow = 1.0F}));

    if (m_plataforma.tracksOverviewState()) {
      auto coluna = ui::column({.align = FlexAlign::Center, .justify = FlexJustify::Center});
      coluna->addChild(ui::button({
          .glyph = "layout-grid",
          .glyphSize = 16.0F * s,
          .tooltip = "Ver todos em tamanho grande",
          .minWidth = kRedondo * s,
          .minHeight = kRedondo * s,
          .padding = 0.0F,
          .radius = kRedondo * 0.5F * s,
          .onClick =
              [this] {
                // a visão geral é do compositor; a ilha sai da frente antes
                PanelManager::instance().close();
                (void)m_plataforma.openOverview();
              },
          .configure = [](Button& b) { b.setRelevo(Button::Relevo::Nicho); },
      }));
      m_poco->addChild(std::move(coluna));
    }

    auto losango = ui::box({
        .out = &m_losango,
        .fill = colorSpecFromRole(ColorRole::Primary),
        .radius = 1.0F * s,
        .width = kLosango * s,
        .height = kLosango * s,
        .participatesInLayout = false,
    });
    losango->setRotation(std::numbers::pi_v<float> / 4.0F);
    losango->setHitTestVisible(false);
    losango->setZIndex(2);
    m_poco->addChild(std::move(losango));
    PanelManager::instance().requestLayout();
  }

  void Espacos::atualizar(Renderer& renderer) {
    if (m_poco == nullptr) {
      return;
    }
    wl_output* const o = saida();
    auto lista = o != nullptr ? m_plataforma.workspaces(o) : m_plataforma.workspaces();
    const auto chaves = m_plataforma.workspaceDisplayKeys(o); // na mesma ordem da lista

    // o vazio do fim, que o compositor guarda de reserva, é o "Novo"
    std::string novo;
    if (lista.size() > 1 && !lista.back().occupied && !lista.back().active && soNumero(lista.back().name)) {
      novo = lista.back().id;
      lista.pop_back();
    }
    if (novo != m_novo || !std::ranges::equal(lista, m_placas, {}, &Workspace::id, &Placa::id)) {
      refazer(lista, novo);
    }

    const auto* tela = o != nullptr ? m_plataforma.findOutputByWl(o) : nullptr;
    const Retangulo area = tela != nullptr
        ? Retangulo{
              static_cast<float>(tela->logicalX), static_cast<float>(tela->logicalY),
              static_cast<float>(tela->logicalWidth), static_cast<float>(tela->logicalHeight)
          }
        : Retangulo{};
    auto abertas = m_plataforma.workspaceWindowAssignments(o);
    // a última em que ele mexeu por cima, como na tela
    std::ranges::stable_sort(abertas, {}, &WorkspaceWindowAssignment::foco);
    std::unordered_map<std::string, std::vector<Janela>> porEspaco;
    std::vector<std::string> todas;
    for (const auto& w : abertas) {
      if (w.minimizeState.has_value() && w.minimizeState->minimized) {
        continue;
      }
      const auto lugar = lugarNaTela(
          {static_cast<float>(w.x), static_cast<float>(w.y), static_cast<float>(w.width), static_cast<float>(w.height)},
          area
      );
      if (lugar.largura > 0.0F) {
        porEspaco[w.workspaceKey].push_back({.id = w.windowId, .lugar = lugar});
        todas.push_back(w.windowId);
      }
    }
    m_fotos.pedir(todas);

    const std::string papel = m_config != nullptr ? m_config->getPaletteWallpaperPath() : std::string{};
    m_aberto = nullptr;
    for (std::size_t i = 0; i < m_placas.size(); ++i) {
      auto& p = m_placas[i];
      vestir(p, lista[i], static_cast<int>(i) + 1);
      if (p.papelVisto != papel) {
        p.papelVisto = papel;
        p.papel->setVisible(!papel.empty());
        if (!papel.empty()) {
          p.papel->setAsyncReadyCallback([] { PanelManager::instance().requestRedraw(); });
          p.papel->setSourceFile(renderer, papel, {.targetSize = 320, .mipmap = true});
        }
      }
      porJanelas(p, i < chaves.size() ? porEspaco[chaves[i]] : std::vector<Janela>{});
      for (auto& q : p.quadros) {
        auto foto = m_fotos.de(q.janela);
        if (foto == nullptr || foto == q.foto) {
          continue;
        }
        q.foto = foto;
        q.imagem->setVisible(q.imagem->setSourceRaw(
            renderer, foto->rgba.data(), foto->rgba.size(), foto->width, foto->height, foto->width * 4,
            PixmapFormat::RGBA, true
        ));
      }
    }
    m_losango->setVisible(m_aberto != nullptr);
  }

  void Espacos::posicionar() {
    if (m_losango == nullptr || m_aberto == nullptr) {
      return;
    }
    const float lado = kLosango * m_escala;
    m_losango->setPosition(
        m_aberto->x() + (m_aberto->width() - lado) * 0.5F, m_aberto->y() + m_aberto->height() - lado * 0.5F
    );
  }

  void Espacos::fechar() {
    m_fotos.fechar();
    m_poco = nullptr;
    m_losango = nullptr;
    m_aberto = nullptr;
    m_novo.clear();
    m_placas.clear();
  }

} // namespace norvald::ilha
