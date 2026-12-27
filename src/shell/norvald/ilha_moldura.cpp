#include "shell/norvald/ilha_moldura.h"

#include "compositors/compositor_platform.h"
#include "config/config_service.h"
#include "render/scene/input_area.h"
#include "shell/control_center/shortcut_registry.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"
#include "ui/controls/box.h"
#include "ui/norvald_estilo.h"
#include "ui/norvald_relevo.h"
#include "ui/style.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <numbers>
#include <wayland-client-protocol.h>

namespace e = norvald::estilo;
namespace r = norvald::relevo;

namespace norvald::ilha {

  namespace {
    constexpr float kCampo = 48.0F; // altura dos poços de cima
    constexpr float kPlaca = 38.0F;
    constexpr float kBusca = 380.0F;
    constexpr float kLosango = 6.0F;
    constexpr float kTecla = 44.0F;
    constexpr std::size_t kMaxAtalhos = 8;

    bool soNumero(const std::string& nome) {
      return !nome.empty() && std::ranges::all_of(nome, [](unsigned char c) { return std::isdigit(c) != 0; });
    }

    bool igual(const Workspace& a, const Workspace& b) {
      return a.id == b.id && a.name == b.name && a.index == b.index && a.active == b.active && a.occupied == b.occupied
          && a.urgent == b.urgent;
    }
  } // namespace

  std::string romano(int numero) {
    if (numero < 1 || numero > 39) {
      return {};
    }
    static constexpr std::array<const char*, 10> kUnidade = {"", "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX"};
    return std::string(static_cast<std::size_t>(numero / 10), 'X') + kUnidade[static_cast<std::size_t>(numero % 10)];
  }

  Moldura::Moldura(const ControlCenterServices& servicos) : m_svc(servicos) {}
  Moldura::~Moldura() = default;

  std::unique_ptr<Flex> Moldura::espacos(float s) {
    m_escala = s;
    m_vistos.clear();
    auto f = ui::row({
        .out = &m_espacos,
        .align = FlexAlign::Center,
        .gap = 4.0F * s,
        .padding = 5.0F * s,
        .minHeight = kCampo * s,
        .maxHeight = kCampo * s,
        .flexGrow = 1.0F,
    });
    r::poco(*f, kCampo * 0.5F * s);
    refazerEspacos();
    return f;
  }

  void Moldura::refazerEspacos() {
    if (m_espacos == nullptr || m_svc.platform == nullptr) {
      return;
    }
    const float s = m_escala;
    wl_output* saida = PanelManager::instance().attachedPanelOutput();
    auto lista = saida != nullptr ? m_svc.platform->workspaces(saida) : m_svc.platform->workspaces();
    if (std::ranges::equal(lista, m_vistos, igual)) {
      return;
    }
    m_vistos = lista;
    while (!m_espacos->children().empty()) {
      m_espacos->removeChild(m_espacos->children().front().get());
    }
    m_aberto = nullptr;

    // o vazio do fim, que o compositor guarda de reserva, é o "+"
    std::string novo;
    if (lista.size() > 1 && !lista.back().occupied && !lista.back().active && soNumero(lista.back().name)) {
      novo = lista.back().id;
      lista.pop_back();
    }
    int numero = 0;
    for (const auto& w : lista) {
      ++numero;
      std::string nome = romano(numero);
      if (!w.name.empty() && !soNumero(w.name)) {
        nome += "   " + w.name;
      }
      Button* b = nullptr;
      m_espacos->addChild(
          ui::button({
              .out = &b,
              .text = nome,
              .fontSize = 15.0F * s,
              .selected = w.active,
              .minHeight = kPlaca * s,
              .maxHeight = kPlaca * s,
              .paddingV = 0.0F,
              .paddingH = 20.0F * s,
              .radius = kPlaca * 0.5F * s,
              .onClick =
                  [this, saida, id = w.id] {
                    if (saida != nullptr) {
                      m_svc.platform->activateWorkspace(saida, id);
                    } else {
                      m_svc.platform->activateWorkspace(id);
                    }
                  },
              .configure =
                  [](Button& botao) {
                    botao.setRelevo(Button::Relevo::Placa);
                    botao.label()->setFontFamily(std::string(e::kLetraTitulo));
                  },
          })
      );
      if (w.active) {
        m_aberto = b;
      }
    }
    m_espacos->addChild(ui::row({.flexGrow = 1.0F}));
    if (!novo.empty()) {
      m_espacos->addChild(ui::button({
          .glyph = "plus",
          .glyphSize = 16.0F * s,
          .tooltip = "Novo espaço",
          .minWidth = kPlaca * s,
          .minHeight = kPlaca * s,
          .padding = 0.0F,
          .radius = kPlaca * 0.5F * s,
          .onClick = [this, novo] { m_svc.platform->activateWorkspace(novo); },
          .configure = [](Button& botao) { botao.setRelevo(Button::Relevo::Nicho); },
      }));
    }
    auto losango = ui::box({
        .out = &m_losango,
        .fill = colorSpecFromRole(ColorRole::Primary),
        .radius = 1.0F * s,
        .width = kLosango * s,
        .height = kLosango * s,
        .visible = m_aberto != nullptr,
        .participatesInLayout = false,
    });
    losango->setRotation(std::numbers::pi_v<float> / 4.0F);
    losango->setHitTestVisible(false);
    losango->setZIndex(2);
    m_espacos->addChild(std::move(losango));
    PanelManager::instance().requestLayout();
  }

  void Moldura::posicionar() {
    if (m_losango == nullptr || m_aberto == nullptr) {
      return;
    }
    const float lado = kLosango * m_escala;
    m_losango->setPosition(
        m_aberto->x() + (m_aberto->width() - lado) * 0.5F, m_aberto->y() + m_aberto->height() - lado * 0.5F
    );
  }

  std::unique_ptr<Flex> Moldura::busca(float s) {
    // Botão com cara de poço: o clique abre a lista deles, a mesma do Cmd+Espaço, já com o campo pronto para digitar.
    auto f = ui::button({
        .glyph = "search",
        .glyphSize = 17.0F * s,
        .contentAlign = ButtonContentAlign::Start,
        .gap = 11.0F * s,
        .onClick = [] { PanelManager::instance().togglePanel("launcher"); },
        .configure = [s](Button& b) {
          Button::ButtonPalette p;
          p.normal = {.bg = r::poco(), .border = clearColorSpec(), .label = e::tintaCalma()};
          p.hover = {.bg = r::poco(), .border = clearColorSpec(), .label = e::tinta()};
          p.pressed = p.hover;
          p.disabled = p.normal;
          b.setCustomPalette(p);
          b.setBackgroundFinish([](RoundedRectStyle& st) { r::afundar(st); });
          b.setPadding(0.0F, 8.0F * s, 0.0F, 18.0F * s);
          b.setMinWidth(kBusca * s);
          b.setMaxWidth(kBusca * s);
          b.setMinHeight(kCampo * s);
          b.setMaxHeight(kCampo * s);
          b.setRadius(kCampo * 0.5F * s);
        },
    });
    f->addChild(ui::label({
        .text = "Buscar apps, arquivos e ajustes",
        .fontSize = 13.5F * s,
        .color = e::tintaCalma(),
        .maxLines = 1,
        .flexGrow = 1.0F,
    }));
    auto tecla = ui::row(
        {.align = FlexAlign::Center, .paddingV = 6.0F * s, .paddingH = 12.0F * s},
        ui::label({.text = "Cmd espaço", .fontSize = 12.0F * s, .color = e::tintaCalma(), .maxLines = 1})
    );
    r::tecla(*tecla, 15.0F * s, 0.6F);
    f->addChild(std::move(tecla));
    return f;
  }

  std::unique_ptr<Flex> Moldura::atalhos(float s) {
    m_escala = s;
    auto f = ui::row({.out = &m_faixa, .align = FlexAlign::Stretch, .gap = 14.0F * s});
    refazerAtalhos();
    return f;
  }

  void Moldura::refazerAtalhos() {
    if (m_faixa == nullptr || m_svc.config == nullptr) {
      return;
    }
    const float s = m_escala;
    const auto& cfg = m_svc.config->config();
    const bool mesmos = m_lista == cfg.controlCenter.shortcuts && m_plugins == cfg.plugins;
    if (!mesmos) {
      m_atalhos.clear();
      m_lista = cfg.controlCenter.shortcuts;
      m_plugins = cfg.plugins;
      const auto servicos = m_svc.shortcutServices();
      for (const auto& um : m_lista) {
        if (m_atalhos.size() == kMaxAtalhos) {
          break;
        }
        if (auto atalho = ShortcutRegistry::create(um.type, servicos)) {
          m_atalhos.push_back({std::move(atalho), nullptr});
        }
      }
    }
    for (std::size_t i = 0; i < m_atalhos.size(); ++i) {
      if (mesmos) {
        m_atalhos[i].atalho->onPanelOpen();
      }
      auto b = ui::button({
          .out = &m_atalhos[i].botao,
          .text = m_atalhos[i].atalho->displayLabel(),
          .glyph = m_atalhos[i].atalho->displayIcon(),
          .fontSize = 13.0F * s,
          .glyphSize = 17.0F * s,
          .minHeight = kTecla * s,
          .maxHeight = kTecla * s,
          .paddingV = 0.0F,
          .paddingH = 10.0F * s,
          .gap = 9.0F * s,
          .width = 1.0F, // todas do mesmo tamanho: quem reparte a sobra é o flexGrow
          .flexGrow = 1.0F,
          .onClick =
              [this, i] {
                m_atalhos[i].atalho->onClick();
                PanelManager::instance().refresh();
              },
          .onRightClick = [this, i] { m_atalhos[i].atalho->onRightClick(); },
      });
      b->inputArea()->setOnAxisHandler([this, i](const InputArea::PointerData& d) {
        const float passos = d.axis == WL_POINTER_AXIS_VERTICAL_SCROLL ? d.scrollSteps() : 0.0F;
        if (passos == 0.0F) {
          return false;
        }
        m_atalhos[i].atalho->onScroll(passos > 0.0F ? -1 : 1);
        return true;
      });
      m_faixa->addChild(std::move(b));
    }
    atualizar();
  }

  void Moldura::atualizar() {
    refazerEspacos();
    for (auto& [atalho, botao] : m_atalhos) {
      if (botao == nullptr) {
        continue;
      }
      botao->setEnabled(atalho->enabled());
      botao->setSelected(atalho->enabled() && atalho->isToggle() && atalho->active());
      botao->setGlyph(atalho->displayIcon());
      if (const std::string nome = atalho->displayLabel(); botao->label() == nullptr || botao->label()->text() != nome) {
        botao->setText(nome);
      }
    }
  }

  void Moldura::fechar() {
    m_espacos = nullptr;
    m_losango = nullptr;
    m_aberto = nullptr;
    m_faixa = nullptr;
    for (auto& um : m_atalhos) {
      um.botao = nullptr;
      um.atalho->onPanelClose();
    }
  }

} // namespace norvald::ilha
