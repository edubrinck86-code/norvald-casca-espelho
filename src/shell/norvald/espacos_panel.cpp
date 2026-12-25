#include "shell/norvald/espacos_panel.h"

#include "compositors/compositor_platform.h"
#include "compositors/workspace_backend.h"
#include "net/http_client.h"
#include "shell/norvald/espacos_nomes.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdlib>

namespace e = norvald::estilo;

namespace {

  // .es-q: uma cor por espaço, na ordem do protótipo (Exemplo, Tese, Financeiro, Huginn)
  constexpr std::uint32_t kCores[] = {0xbdd394, 0xdca774, 0x9fc6c0, 0xc79ab0};

  std::string encurtarCasa(const std::string& caminho) {
    const char* casa = std::getenv("HOME");
    if (casa != nullptr && *casa != '\0' && caminho.starts_with(casa)) {
      return "~" + caminho.substr(std::string(casa).size());
    }
    return caminho;
  }

} // namespace

std::string norvald::nomeDoEspaco(const Workspace& w) {
  if (auto p = EspacosNomes::instancia().de(w.name); p.has_value() && !p->nome.empty()) {
    return p->nome;
  }
  return "Área " + (w.name.empty() ? std::to_string(w.index + 1) : w.name);
}

std::vector<Workspace> norvald::espacosEmUso(CompositorPlatform* platform) {
  std::vector<Workspace> areas;
  if (platform == nullptr) {
    return areas;
  }
  for (auto& w : platform->workspaces()) {
    auto igual = std::ranges::find_if(areas, [&w](const Workspace& a) { return a.name == w.name; });
    if (igual == areas.end()) {
      areas.push_back(w);
    } else if (w.active) {
      *igual = w;
    }
  }
  std::ranges::sort(areas, [](const Workspace& a, const Workspace& b) { return a.index < b.index; });
  std::erase_if(areas, [](const Workspace& w) {
    return !w.active && !w.occupied && !EspacosNomes::instancia().de(w.name).has_value();
  });
  return areas;
}

NorvaldEspacosPanel::NorvaldEspacosPanel(ControlCenterServices services) : m_svc(services) {}

NorvaldEspacosPanel::~NorvaldEspacosPanel() { *m_vivo = false; }

void NorvaldEspacosPanel::create() {
  const float s = contentScale();
  auto raiz = ui::column({.out = &m_raiz, .align = FlexAlign::Stretch, .gap = e::rBloco * s, .padding = e::rBloco * s});
  // título do painel em Caslon (padrão de tipo, 22/12)
  raiz->addChild(ui::row(
      {.align = FlexAlign::Center, .paddingH = 2 * s},
      ui::label({.text = "Espaços de trabalho", .fontSize = e::tTitulo * s, .fontFamily = std::string(e::fonteSerifa),
                 .color = e::tinta(), .flexGrow = 1.0F})
  ));
  raiz->addChild(ui::column({.out = &m_grade, .align = FlexAlign::Stretch, .gap = e::rGrupo * s}));
  setRoot(std::move(raiz));
  m_sujo = true;
}

void NorvaldEspacosPanel::onOpen(std::string_view context) {
  m_sujo = true;
  m_escolhendo = context == "novo"; // "+ Novo espaço" do painel do centro abre direto na escolha da pasta
  lerTrabalhos();
}

void NorvaldEspacosPanel::onClose() {
  m_raiz = m_grade = nullptr;
  clearReleasedRoot();
}

void NorvaldEspacosPanel::lerTrabalhos() {
  if (m_svc.httpClient == nullptr) {
    return;
  }
  HttpRequest req;
  req.url = "http://127.0.0.1:8794/trabalhos";
  m_svc.httpClient->request(std::move(req), [this, vivo = std::weak_ptr<bool>(m_vivo)](HttpResponse res) {
    auto v = vivo.lock();
    if (v == nullptr || !*v || !res.transportOk || res.status != 200) {
      return; // motor parado: os espaços aparecem sem a pasta
    }
    const auto lista = nlohmann::json::parse(res.body, nullptr, false);
    if (!lista.is_array()) {
      return;
    }
    m_trabalhos.clear();
    for (const auto& t : lista) {
      m_trabalhos.push_back({t.value("nome", ""), t.value("raiz", "")});
    }
    m_sujo = true;
    PanelManager::instance().refreshPanel("espacos");
  });
}

// a pasta escolhida vai para a 1ª área sem nome e sem janelas (ou a aberta, se ela ainda não tem nome)
void NorvaldEspacosPanel::novoEspaco(const Trabalho& t) {
  if (m_svc.platform == nullptr) {
    return;
  }
  auto areas = m_svc.platform->workspaces();
  std::ranges::sort(areas, [](const Workspace& a, const Workspace& b) { return a.index < b.index; });
  auto& nomes = norvald::EspacosNomes::instancia();
  const Workspace* alvo = nullptr;
  for (const auto& w : areas) {
    if (w.active && !nomes.de(w.name).has_value() && !w.occupied) {
      alvo = &w;
      break;
    }
  }
  for (const auto& w : areas) {
    if (alvo == nullptr && !nomes.de(w.name).has_value() && !w.occupied) {
      alvo = &w;
    }
  }
  if (alvo == nullptr) {
    m_escolhendo = false;
    m_sujo = true;
    PanelManager::instance().refreshPanel("espacos");
    return; // todas as áreas ocupadas: o aviso aparece no cartão
  }
  nomes.dar(alvo->name, {t.nome, t.raiz});
  const std::string id = alvo->id;
  m_svc.platform->activateWorkspace(id);
  PanelManager::instance().closePanelById("espacos");
}

void NorvaldEspacosPanel::refazer() {
  m_sujo = false;
  if (m_grade == nullptr) {
    return;
  }
  const float s = contentScale();
  m_grade->clearChildren();

  // uma área por nome (com duas telas o labwc pode repetir o grupo)
  std::vector<Workspace> areas;
  if (m_svc.platform != nullptr) {
    for (auto& w : m_svc.platform->workspaces()) {
      auto igual = std::ranges::find_if(areas, [&w](const Workspace& a) { return a.name == w.name; });
      if (igual == areas.end()) {
        areas.push_back(w);
      } else if (w.active) {
        *igual = w;
      }
    }
  }
  std::ranges::sort(areas, [](const Workspace& a, const Workspace& b) { return a.index < b.index; });
  // só aparecem os espaços em uso (com pasta, com janelas ou o aberto); os livres ficam para "+ Novo espaço"
  const bool haLivre = std::ranges::any_of(areas, [](const Workspace& w) {
    return !norvald::EspacosNomes::instancia().de(w.name).has_value() && !w.occupied;
  });
  std::erase_if(areas, [](const Workspace& w) {
    return !w.active && !w.occupied && !norvald::EspacosNomes::instancia().de(w.name).has_value();
  });

  if (m_escolhendo) {
    // escolher a pasta do espaço novo: os trabalhos do motor
    auto lista = ui::column({.align = FlexAlign::Stretch, .gap = e::rColado * s});
    lista->addChild(ui::label({.text = haLivre ? "Escolha a pasta do novo espaço" : "Todas as áreas estão em uso",
                               .fontSize = e::tLegenda * s, .color = e::tinta3()}));
    if (haLivre) {
      for (const auto& t : m_trabalhos) {
        const Trabalho copia = t;
        lista->addChild(ui::button(
            {.text = t.nome + "   " + encurtarCasa(t.raiz), .glyph = "folder", .fontSize = e::tCorpo * s, .glyphSize = e::iBotao * s,
             .contentAlign = ButtonContentAlign::Start, .customPalette = norvald::paletas::navegacao(),
             .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s, .gap = e::rGrupo * s, .radius = 10 * s,
             .onClick = [this, copia] { novoEspaco(copia); }}
        ));
      }
      if (m_trabalhos.empty()) {
        lista->addChild(ui::label({.text = "O motor não respondeu; as pastas aparecem quando ele estiver no ar.",
                                   .fontSize = e::tLegenda * s, .color = e::tinta3()}));
      }
    }
    lista->addChild(ui::button({.text = "Voltar", .fontSize = e::tLegenda * s, .customPalette = norvald::paletas::botao(false),
                                .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s, .radius = 9 * s, .onClick = [this] {
                                  m_escolhendo = false;
                                  m_sujo = true;
                                  PanelManager::instance().refreshPanel("espacos");
                                }}));
    m_grade->addChild(std::move(lista));
    return;
  }

  std::unique_ptr<Flex> linha;
  for (std::size_t i = 0; i < areas.size(); ++i) {
    const Workspace& w = areas[i];
    const std::string nome = norvald::nomeDoEspaco(w);
    const auto pasta = norvald::EspacosNomes::instancia().de(w.name);
    const std::string sub = pasta.has_value() ? encurtarCasa(pasta->pasta) : std::string("sem pasta");
    const std::string estado = w.active ? "aberto agora" : (w.occupied ? "com janelas" : "vazio");

    // .es-card / .es-card.sel: o escolhido com borda e fundo do destaque
    auto paleta = norvald::paletas::cartao();
    if (w.active) {
      paleta.normal.bg = e::destaque(0.12F);
      paleta.normal.border = e::destaque(0.6F);
      paleta.hover.bg = e::destaque(0.16F);
      paleta.hover.border = e::destaque(0.6F);
    }
    const std::string id = w.id;
    auto cartao = ui::button({.contentAlign = ButtonContentAlign::Start, .customPalette = paleta, .padding = e::rBloco * s,
                              .radius = 14 * s, .flexGrow = 1.0F, .onClick = [this, id] {
                                if (m_svc.platform != nullptr) {
                                  m_svc.platform->activateWorkspace(id);
                                }
                                PanelManager::instance().closePanelById("espacos");
                              }});
    auto corpo = ui::column({.align = FlexAlign::Stretch, .gap = e::rGrupo * s, .flexGrow = 1.0F});
    corpo->addChild(ui::row(
        {.align = FlexAlign::Center, .gap = e::rGrupo * s},
        ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center,
                 .fill = fixedColorSpec(e::rgb(kCores[i % std::size(kCores)])), .radius = 10 * s, .width = 36 * s,
                 .height = 36 * s},
                ui::glyph({.glyph = "folder", .glyphSize = e::iLista * s,
                           .color = fixedColorSpec(e::rgb(0x24170f))})), // o fundo é pastel nos dois modos
        ui::column({.align = FlexAlign::Start, .gap = 1 * s, .flexGrow = 1.0F},
                   ui::label({.text = nome, .fontSize = e::tSubtitulo * s, .fontWeight = FontWeight::SemiBold,
                              .color = e::tinta(), .maxLines = 1}),
                   ui::label({.text = sub, .fontSize = e::tLegenda * s, .color = e::tinta3(), .maxLines = 1}))
    ));
    // .es-num: bolinha do estado e o texto
    corpo->addChild(ui::row(
        {.align = FlexAlign::Center, .gap = e::rColado * s},
        ui::box({.fill = w.active ? e::destaque() : (w.occupied ? e::ambar() : e::linhaForte()), .radius = 3 * s,
                 .width = 6 * s, .height = 6 * s}),
        ui::label({.text = estado, .fontSize = e::tLegenda * s, .color = e::tinta2()})
    ));
    cartao->addChild(std::move(corpo));

    if (!linha) {
      linha = ui::row({.align = FlexAlign::Stretch, .gap = e::rGrupo * s});
    }
    linha->addChild(std::move(cartao));
    if (linha->children().size() == 2) {
      m_grade->addChild(std::move(linha));
    }
  }
  // .es-novo: borda tracejada no protótipo; aqui contorno forte e o texto apagado
  auto paletaNovo = norvald::paletas::botao(false);
  auto novo = ui::button({.text = "+ Novo espaço", .fontSize = e::tCorpo * s, .customPalette = paletaNovo, .minHeight = 84 * s,
                          .radius = 14 * s, .flexGrow = 1.0F, .onClick = [this] {
                            m_escolhendo = true;
                            m_sujo = true;
                            lerTrabalhos();
                            PanelManager::instance().refreshPanel("espacos");
                          }});
  if (!linha) {
    linha = ui::row({.align = FlexAlign::Stretch, .gap = e::rGrupo * s});
    linha->addChild(std::move(novo));
    linha->addChild(ui::row({.flexGrow = 1.0F}));
  } else {
    linha->addChild(std::move(novo));
  }
  m_grade->addChild(std::move(linha));
}

float NorvaldEspacosPanel::measureContentHeight(Renderer& renderer, float contentWidth) {
  if (m_raiz == nullptr) {
    return 0.0F;
  }
  if (m_sujo) {
    refazer();
  }
  m_raiz->setSize(contentWidth, 0.0F);
  LayoutConstraints c;
  c.setExactWidth(contentWidth);
  return m_raiz->measure(renderer, c).height;
}

void NorvaldEspacosPanel::doLayout(Renderer& renderer, float width, float height) {
  if (m_raiz == nullptr) {
    return;
  }
  m_raiz->setSize(width, height);
  m_raiz->layout(renderer);
}

void NorvaldEspacosPanel::doUpdate(Renderer& /*renderer*/) {
  if (m_raiz != nullptr && m_sujo) {
    refazer();
  }
}
