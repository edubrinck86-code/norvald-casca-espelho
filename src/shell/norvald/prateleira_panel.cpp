#include "shell/norvald/prateleira_panel.h"

#include "net/http_client.h"
#include "net/url_open.h"
#include "render/scene/input_area.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/ficha_documento.h"
#include "shell/norvald/prateleira_dnd.h"
#include "shell/norvald/prateleira_lista.h"
#include "shell/norvald/prateleira_transito.h"
#include "ui/controls/box.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/panel/panel_manager.h"
#include "shell/wayland/clipboard_service.h"
#include "ui/builders.h"
#include "ui/controls/scroll_view.h"
#include "net/uri.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>

namespace e = norvald::estilo;
namespace fs = std::filesystem;

namespace {
  // régua v4: texto a 20 px da borda do painel, 8 entre linhas, 12 entre blocos
  constexpr float kPad = 20.0F;
  constexpr std::uint32_t kEsc = 0xff1b;
  NorvaldPrateleiraPanel* s_atual = nullptr;

  ColorSpec cobreSobre() { return e::porModo(e::rgb(0xe0a15e, 0.16F), e::rgb(0x8a5a12, 0.16F)); }
} // namespace

NorvaldPrateleiraPanel::NorvaldPrateleiraPanel(ControlCenterServices services) : m_svc(services) {
  ler();
  s_atual = this;
  m_arrasto.abrir = [](const std::string& c) { return net::openFile(c); };
  // o Arquivos guarda por aqui (prateleira_transito.h); sem painel registrado o gancho fica vazio
  norvald::prateleira::ganchoPrateleira() = [](bool mostrar) {
    if (s_atual != nullptr) {
      s_atual->transito(mostrar);
    }
  };
}

NorvaldPrateleiraPanel::~NorvaldPrateleiraPanel() {
  *m_vivo = false;
  aoSuperficie(nullptr);
  if (s_atual == this) {
    s_atual = nullptr;
    norvald::prateleira::ganchoPrateleira() = nullptr;
  }
}

void NorvaldPrateleiraPanel::recolherDepois(int ms) {
  m_fecha.start(std::chrono::milliseconds(ms), [] { PanelManager::instance().closePanelById("prateleira"); });
}

void NorvaldPrateleiraPanel::transito(bool mostrar) {
  ler();
  m_sujo = true;
  auto& pm = PanelManager::instance();
  if (mostrar && !pm.isOpenPanel("prateleira")) {
    pm.openPanel("prateleira", PanelOpenRequest{.context = "transito"});
    return; // onOpen arma os 2 s
  }
  if (pm.isOpenPanel("prateleira")) {
    pm.refreshPanel("prateleira");
    if (mostrar && !m_dentro && !m_arrastando) {
      recolherDepois(2000);
    }
  }
}

void NorvaldPrateleiraPanel::aoSuperficie(wl_surface* superficie) {
  auto& dnd = norvald::PrateleiraDnd::instance();
  if (m_superficie != nullptr) {
    dnd.removerAlvo(m_superficie);
  }
  m_superficie = superficie;
  if (superficie == nullptr) {
    return;
  }
  norvald::PrateleiraDnd::Alvo alvo;
  alvo.aoEntrar = [this] { aoArrastoEntrar(); };
  alvo.aoMover = [this](float, float y) { aoArrastoMover(y); };
  alvo.aoSair = [this] { aoArrastoSair(); };
  alvo.aoSoltar = [this](const std::string& texto, float, float y) { aoArrastoSoltar(texto, y); };
  dnd.registrarAlvo(superficie, std::move(alvo));
}

void NorvaldPrateleiraPanel::aoArrastoEntrar() {
  norvald::arrastoNoPainel() = true;
  m_fecha.stop();
  if (!m_arrastando) { // o arrasto veio de outro lugar que não a borda
    m_arrastando = true;
    m_arrasto.comecar();
    m_sujo = true;
    PanelManager::instance().refreshPanel("prateleira");
  }
}

void NorvaldPrateleiraPanel::aoArrastoMover(float y) {
  const auto d = norvald::PrateleiraArrasto::destinoEm(y, m_altura, contentScale());
  if (d != m_arrasto.atual()) {
    m_arrasto.sobre(d);
    m_sujo = true;
    PanelManager::instance().refreshPanel("prateleira");
  }
}

// saiu sem soltar, ou o compositor cancelou (Esc): recolhe
void NorvaldPrateleiraPanel::aoArrastoSair() {
  norvald::arrastoNoPainel() = false;
  m_arrasto.cancelar();
  recolherDepois(300);
}

void NorvaldPrateleiraPanel::aoArrastoSoltar(const std::string& uriList, float y) {
  norvald::arrastoNoPainel() = false;
  const auto destino = norvald::PrateleiraArrasto::destinoEm(y, m_altura, contentScale());
  const auto r = m_arrasto.soltar(destino, norvald::caminhosDoTexto(uriList));
  m_arrastando = false;
  ler();
  m_aviso = r.aviso;
  m_sujo = true;
  PanelManager::instance().refreshPanel("prateleira");
  recolherDepois(2000); // deixa ler o aviso
}

bool NorvaldPrateleiraPanel::handleGlobalKey(std::uint32_t sym, std::uint32_t /*modifiers*/, bool pressed,
                                             bool /*preedit*/, bool /*repeat*/) {
  if (pressed && sym == kEsc && m_arrastando) {
    m_arrasto.cancelar();
    m_arrastando = false;
    PanelManager::instance().closePanelById("prateleira");
    return true;
  }
  return false;
}

void NorvaldPrateleiraPanel::create() {
  const float s = contentScale();
  auto raiz = ui::column({.out = &m_raiz, .align = FlexAlign::Stretch, .gap = 0.0F, .padding = kPad * s});
  raiz->addChild(ui::column({.out = &m_lista, .align = FlexAlign::Stretch, .gap = e::rGrupo * s, .flexGrow = 1.0F}));

  // sair da gaveta fecha (o protótipo espera 450 ms, para não fechar num tremor do mouse)
  auto area = ui::inputArea({.out = &m_area,
                             .onEnter = [this](const InputArea::PointerData&) {
                               m_dentro = true;
                               m_fecha.stop();
                             },
                             .onLeave = [this]() {
                               m_dentro = false;
                               if (!m_arrastando) {
                                 recolherDepois(450);
                               }
                             }});
  area->addChild(std::move(raiz));
  setRoot(std::move(area));
  m_sujo = true;
}

void NorvaldPrateleiraPanel::onOpen(std::string_view context) {
  ler(); // o Arquivos também guarda aqui
  m_aviso.clear();
  m_sujo = true;
  m_dentro = false;
  m_arrastando = context == "arrastando";
  if (m_arrastando) {
    m_arrasto.comecar();
  } else {
    m_arrasto.cancelar();
  }
  // Cmd+C/X no Arquivos: aparece por ~2 s e recolhe (o mouse em cima segura)
  if (context == "transito") {
    recolherDepois(2000);
  }
  lerMotor();
}

void NorvaldPrateleiraPanel::onClose() {
  m_fecha.stop();
  m_arrastando = false;
  m_arrasto.cancelar();
  norvald::arrastoNoPainel() = false;
  m_area = nullptr;
  m_raiz = m_lista = nullptr;
  clearReleasedRoot();
}

void NorvaldPrateleiraPanel::lerMotor() {
  if (m_svc.httpClient == nullptr) {
    return;
  }
  HttpRequest req;
  req.url = "http://127.0.0.1:8794/trabalhos";
  m_svc.httpClient->request(std::move(req), [this, vivo = std::weak_ptr<bool>(m_vivo)](HttpResponse res) {
    auto v = vivo.lock();
    if (v == nullptr || !*v) {
      return;
    }
    m_motorNoAr = res.transportOk && res.status == 200;
    m_motorTrabalhos = 0;
    if (m_motorNoAr) {
      const auto lista = nlohmann::json::parse(res.body, nullptr, false);
      m_motorTrabalhos = lista.is_array() ? lista.size() : 0;
    }
    m_sujo = true;
    PanelManager::instance().refreshPanel("prateleira");
  });
}

void NorvaldPrateleiraPanel::colar() {
  const auto texto = m_svc.clipboard != nullptr ? m_svc.clipboard->clipboardText() : std::nullopt;
  const auto novos = texto.has_value() ? norvald::caminhosDoTexto(*texto) : std::vector<std::string>{};
  std::size_t entrou = 0;
  for (const auto& c : novos) {
    if (std::ranges::find(m_itens, c) == m_itens.end()) {
      m_itens.push_back(c);
      ++entrou;
    }
  }
  m_aviso = novos.empty() ? "Nada para colar: copie um arquivo no Arquivos (Ctrl+C) e volte aqui."
                          : (entrou == 0 ? "Já estava na prateleira." : "");
  gravar();
  m_sujo = true;
  PanelManager::instance().refreshPanel("prateleira");
}

void NorvaldPrateleiraPanel::refazer(Renderer& renderer) {
  m_sujo = false;
  if (m_lista == nullptr) {
    return;
  }
  const float s = contentScale();
  m_lista->clearChildren();

  // .lat-cab: só o título (o alfinete sem ação saiu, R5)
  m_lista->addChild(ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingH = e::rColado * s},
                            ui::label({.text = "Prateleira rápida", .fontSize = e::tSubtitulo * s, .fontWeight = FontWeight::SemiBold,
                                       .color = e::tinta(), .flexGrow = 1.0F})));

  // .motor-lat: anel do motor, texto e "atividade ›"; fundo .05, raio 10
  auto motor = ui::button({.contentAlign = ButtonContentAlign::Start, .customPalette = norvald::paletas::cartao(),
                           .paddingV = e::rGrupo * s, .paddingH = e::rGrupo * s, .gap = e::rGrupo * s, .radius = 10 * s, .onClick = [] {
                             PanelManager::instance().closePanelById("prateleira");
                             PanelManager::instance().openPanel("central", PanelOpenRequest{.context = "motor"});
                           }});
  motor->addChild(ui::box({.width = 14 * s, .height = 14 * s, .configure = [s, noAr = m_motorNoAr](Box& b) {
                             b.setFill(e::transparente());
                             b.setBorder(noAr ? e::destaque() : e::linhaForte(), 2.5F * s);
                             b.setRadius(7 * s);
                           }}));
  motor->addChild(ui::label({.text = m_motorNoAr ? "motor no ar · " + std::to_string(m_motorTrabalhos) + " trabalhos"
                                                 : "motor parado",
                             .fontSize = e::tCorpo * s, .color = e::tinta2(), .maxLines = 1, .flexGrow = 1.0F}));
  motor->addChild(ui::label({.text = "atividade ›", .fontSize = e::tLegenda * s, .color = e::tinta3()}));
  m_lista->addChild(std::move(motor));

  // .pr-cab: "3 itens · …" e Limpar como texto
  auto cab = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s});
  cab->addChild(ui::label({.text = m_itens.empty() ? "Guarde à mão o que vai usar já"
                                                   : std::to_string(m_itens.size()) +
                                                         (m_itens.size() > 1 ? " itens" : " item") +
                                                         " · copie para qualquer app",
                           .fontSize = e::tLegenda * s, .color = e::tinta2(), .maxLines = 1, .flexGrow = 1.0F}));
  if (!m_itens.empty()) {
    auto link = norvald::paletas::icone();
    link.normal.label = e::tinta3();
    link.hover.bg = e::transparente();
    link.hover.label = e::tinta();
    cab->addChild(ui::button({.text = "Limpar", .fontSize = e::tLegenda * s, .customPalette = link, .padding = 0.0F,
                              .onClick = [this] {
                                for (const auto& c : m_itens) {
                                  norvald::prateleira::esquecer(c);
                                }
                                m_itens.clear();
                                gravar();
                                m_sujo = true;
                                PanelManager::instance().refreshPanel("prateleira");
                              }}));
  }
  m_lista->addChild(std::move(cab));

  // .pr-fila: duas colunas de cartões; .pr-it: fundo .05, borda, raio 12, ficha a 80% e o nome de 11 px.
  // Clicar abre; o ícone de cópia leva o arquivo para colar em qualquer app; ✕ tira; botão direito mostra no Arquivos.
  auto rolagem = ui::scrollView({.scrollbarVisible = true, .viewportPaddingH = 0.0F, .viewportPaddingV = 0.0F,
                                 .flexGrow = 1.0F});
  Flex* fila = rolagem->content();
  fila->setAlign(FlexAlign::Stretch);
  fila->setGap(8 * s);
  // o lugar da barra fica sempre reservado: sem descontá-lo o cartão da direita saía cortado (22/12)
  rolagem->setReserveScrollbarGutter(true);
  const float barra = (Style::scrollbarWidth + Style::scrollbarGap) * s;
  const float larguraCartao = std::floor((m_largura - 2 * kPad * s - e::rGrupo * s - barra) / 2.0F);
  std::unique_ptr<Flex> par;
  const auto icone = [s](std::string_view g, std::string dica, std::function<void()> f) {
    auto p = norvald::paletas::icone();
    p.normal.label = e::tinta3();
    return ui::button({.glyph = std::string(g), .glyphSize = e::iTexto * s, .customPalette = p, .tooltip = std::move(dica),
                       .radius = 5 * s, .width = 18 * s, .height = 18 * s, .onClick = std::move(f)});
  };
  for (std::size_t i = 0; i < m_itens.size(); ++i) {
    const std::string caminho = m_itens[i];
    const fs::path p(caminho);
    // recortado (Cmd+X): 55% de opacidade, contorno cobre e "· recortado" no nome. O Box não traça pontilhado:
    // o contorno é contínuo (diferença registrada no INTEGRACAO-U7).
    const bool recortado = norvald::prateleira::ehRecortado(caminho);
    auto paleta = norvald::paletas::cartao();
    if (recortado) {
      paleta.normal.border = paleta.hover.border = paleta.pressed.border = e::cobre();
    }
    auto cartao = ui::button({.customPalette = paleta, .tooltip = caminho, .paddingTop = 4 * s,
                              .paddingRight = 4 * s, .paddingBottom = 9 * s, .paddingLeft = 4 * s, .radius = 12 * s,
                              .width = larguraCartao, .onClick = [caminho] { (void)net::openFile(caminho); },
                              .onRightClick = [caminho] {
                                if (auto& f = norvald::abrirNoArquivos(); f) {
                                  PanelManager::instance().closePanelById("prateleira");
                                  f(fs::path(caminho).parent_path().string());
                                }
                              }});
    auto col = ui::column({.align = FlexAlign::Center, .gap = e::rGrupo * s, .flexGrow = 1.0F});
    auto cantos = ui::row({.align = FlexAlign::Center, .justify = FlexJustify::SpaceBetween, .fillWidth = true});
    cantos->addChild(icone("copy", "Copiar para colar em outro app", [this, caminho] {
      if (m_svc.clipboard != nullptr) {
        (void)m_svc.clipboard->copyText("file://" + caminho, "text/uri-list");
        m_aviso = "Copiado. Cole em qualquer app.";
        m_sujo = true;
        PanelManager::instance().refreshPanel("prateleira");
      }
    }));
    cantos->addChild(icone("x", "Tirar da prateleira", [this, caminho] {
      std::erase(m_itens, caminho);
      norvald::prateleira::esquecer(caminho);
      gravar();
      m_sujo = true;
      PanelManager::instance().refreshPanel("prateleira");
    }));
    col->addChild(std::move(cantos));
    col->addChild(norvald::fichaComMiniatura(p, false, s, 0.8F, false, renderer, [vivo = m_vivo, this] {
      if (*vivo) {
        m_sujo = true;
        PanelManager::instance().refreshPanel("prateleira");
      }
    }));
    col->addChild(ui::label({.text = p.filename().string(), .fontSize = e::tLegenda * s, .color = e::tinta2(),
                             .maxWidth = larguraCartao - e::rBloco * s, .maxLines = 2,
                             .textAlign = TextAlign::Center, .ellipsize = TextEllipsize::Middle}));
    if (recortado) {
      col->addChild(ui::label({.text = "· recortado", .fontSize = e::tLegenda * s, .color = e::cobre(), .maxLines = 1}));
      cartao->setOpacity(0.55F);
    }
    cartao->addChild(std::move(col));
    if (par == nullptr) {
      par = ui::row({.align = FlexAlign::Start, .gap = e::rGrupo * s});
    }
    par->addChild(std::move(cartao));
    if (par->children().size() == 2 || i + 1 == m_itens.size()) {
      fila->addChild(std::move(par));
      par.reset();
    }
  }
  // .pr-solta: 70 px, borda tracejada no protótipo (aqui contínua), "+" no meio; aqui cola o que foi copiado
  auto solta = norvald::paletas::botao(false);
  solta.normal.label = e::tinta3();
  fila->addChild(ui::button({.text = m_itens.empty() ? "+  Cole aqui o que copiou" : "+", .fontSize = e::tLegenda * s,
                             .customPalette = solta, .tooltip = "Colar aqui o que você copiou (Ctrl+C no Arquivos)",
                             .minHeight = 70 * s, .radius = 10 * s, .onClick = [this] { colar(); }}));
  m_lista->addChild(std::move(rolagem));
  // #pr-acoes: só enquanto arrasta. Três destinos de 40 px, 8 entre eles, colados no rodapé (destinoEm conta com isso)
  if (m_arrastando) {
    using norvald::DestinoArrasto;
    for (const auto d : {DestinoArrasto::Motor, DestinoArrasto::Converter, DestinoArrasto::AbrirCom}) {
      Button::ButtonPalette pal;
      pal.borderWidth = 1.0F;
      pal.normal = {.bg = e::transparente(), .border = e::linhaForte(), .label = e::tinta2()};
      pal.hover = pal.pressed = pal.normal;
      pal.selected = Button::ButtonStateColors{.bg = cobreSobre(), .border = e::cobre(), .label = e::tinta()};
      m_lista->addChild(ui::button({.text = norvald::PrateleiraArrasto::rotulo(d), .fontSize = e::tCorpo * s,
                                    .selected = m_arrasto.atual() == d, .customPalette = pal,
                                    .minHeight = norvald::PrateleiraArrasto::kAlturaDestino * s,
                                    .radius = 12 * s}));
    }
  }
  if (!m_aviso.empty() && !m_arrastando) {
    m_lista->addChild(ui::label({.text = m_aviso, .fontSize = e::tLegenda * s, .color = e::tinta3()}));
  }
}

void NorvaldPrateleiraPanel::doLayout(Renderer& renderer, float width, float height) {
  if (m_raiz == nullptr) {
    return;
  }
  m_altura = height;
  if (std::abs(m_largura - width) >= 1.0F) {
    m_largura = width; // o painel tira a margem dele: só aqui se sabe a largura que sobra para os cartões
    refazer(renderer);
  }
  if (m_area != nullptr) {
    m_area->setSize(width, height);
  }
  m_raiz->setSize(width, height);
  m_raiz->layout(renderer);
}

void NorvaldPrateleiraPanel::doUpdate(Renderer& renderer) {
  if (m_raiz != nullptr && m_sujo) {
    refazer(renderer);
  }
}

void NorvaldPrateleiraPanel::ler() { m_itens = norvald::PrateleiraLista::ler(); }

void NorvaldPrateleiraPanel::gravar() const { norvald::PrateleiraLista::gravar(m_itens); }
