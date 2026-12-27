#include "shell/norvald/ilha_moldura.h"

#include "config/config_service.h"
#include "render/scene/input_area.h"
#include "shell/control_center/shortcut_registry.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"
#include "ui/norvald_estilo.h"
#include "ui/norvald_relevo.h"
#include "ui/style.h"

#include <algorithm>
#include <wayland-client-protocol.h>

namespace e = norvald::estilo;
namespace r = norvald::relevo;

namespace norvald::ilha {

  namespace {
    constexpr float kCampo = 48.0F; // altura dos poços de cima
    constexpr float kBusca = 380.0F;
    constexpr float kOnde = 60.0F;  // a linha do nome da página
    constexpr float kTecla = 44.0F;
    constexpr std::size_t kMaxAtalhos = 8;
  } // namespace

  Moldura::Moldura(const ControlCenterServices& servicos) : m_svc(servicos) {
    if (servicos.platform != nullptr) {
      m_espacos = std::make_unique<Espacos>(*servicos.platform, servicos.config);
    }
  }
  Moldura::~Moldura() = default;

  std::unique_ptr<Flex> Moldura::espacos(float s) {
    m_escala = s;
    return m_espacos != nullptr ? m_espacos->criar(s) : ui::row({.flexGrow = 1.0F});
  }

  void Moldura::posicionar() {
    if (m_espacos != nullptr) {
      m_espacos->posicionar();
    }
  }

  std::unique_ptr<Flex> Moldura::lado(float s, std::unique_ptr<Flex> botoes) {
    auto f = ui::column({.align = FlexAlign::Stretch, .justify = FlexJustify::SpaceBetween});
    f->addChild(busca(s));
    auto embaixo = ui::row({
        .align = FlexAlign::Center,
        .gap = 10.0F * s,
        .paddingH = 6.0F * s,
        .minHeight = kOnde * s,
    });
    embaixo->addChild(ui::label({
        .out = &m_onde,
        .text = m_pagina,
        .fontSize = 26.0F * s,
        .color = e::tinta(),
        .maxLines = 1,
        .flexGrow = 1.0F,
        .configure = [](Label& l) { l.setFontFamily(std::string(e::kLetraTitulo)); },
    }));
    embaixo->addChild(std::move(botoes));
    f->addChild(std::move(embaixo));
    return f;
  }

  void Moldura::onde(const std::string& pagina) {
    m_pagina = pagina;
    if (m_onde != nullptr) {
      m_onde->setText(pagina);
    }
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
          m_atalhos.push_back({std::move(atalho), nullptr, um.type});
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
    vestirAtalhos();
  }

  void Moldura::atualizar(Renderer& renderer) {
    if (m_espacos != nullptr) {
      m_espacos->atualizar(renderer);
    }
    vestirAtalhos();
  }

  void Moldura::vestirAtalhos() {
    for (auto& [atalho, botao, tipo] : m_atalhos) {
      if (botao == nullptr) {
        continue;
      }
      botao->setEnabled(atalho->enabled());
      botao->setSelected(atalho->enabled() && atalho->isToggle() && atalho->active());
      botao->setGlyph(atalho->displayIcon());
      const std::string dito = atalho->displayLabel();
      const std::string nome = tipo == "wifi" || tipo == "network" ? "Wi-Fi" : tipo == "bluetooth" ? "Bluetooth" : dito;
      if (botao->label() == nullptr || botao->label()->text() != nome) {
        botao->setText(nome);
      }
      botao->setTooltip(dito == nome ? std::string{} : dito);
    }
  }

  void Moldura::fechar() {
    if (m_espacos != nullptr) {
      m_espacos->fechar();
    }
    m_onde = nullptr;
    m_faixa = nullptr;
    for (auto& um : m_atalhos) {
      um.botao = nullptr;
      um.atalho->onPanelClose();
    }
  }

} // namespace norvald::ilha
