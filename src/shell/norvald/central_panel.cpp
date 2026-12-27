#include "shell/norvald/central_panel.h"

#include "shell/norvald/janela_padrao.h"

#include "core/deferred_call.h"
#include "shell/norvald/central_pagina_contas.h"
#include "shell/norvald/central_estilo.h"

#include "config/config_service.h"
#include "compositors/compositor_platform.h"
#include "dbus/bluetooth/bluetooth_service.h"
#include "dbus/network/inetwork_service.h"
#include "dbus/power/power_profiles_service.h"
#include "dbus/upower/upower_service.h"
#include "ipc/ipc_service.h"
#include "pipewire/pipewire_service.h"
#include "shell/norvald/contas_online.h"
#include "shell/norvald/listas_conexao.h"
#include "shell/norvald/papel_do_dia.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/norvald/padroes.h"
#include "net/http_client.h"
#include "shell/panel/panel_manager.h"
#include "shell/wallpaper/wallpaper.h"
#include "shell/wallpaper/wallpaper_paths.h"
#include "system/directory_scanner.h"
#include "system/brightness_service.h"
#include "shell/wayland/background_effect_globals.h"
#include "shell/wayland/clipboard_service.h"
#include "system/hardware_info.h"
#include "system/process.h"
#include "wayland/wayland_connection.h"
#include "system/system_monitor_service.h"
#include "app/build_info.h"
#include "ui/builders.h"
#include "ui/controls/button.h"
#include "ui/controls/image.h"
#include "ui/controls/scroll_view.h"
#include "ui/controls/toggle.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <system_error>
#include <nlohmann/json.hpp>
#include <fstream>

namespace e = norvald::estilo;
namespace c4 = norvald::central;

namespace {

  struct Secao {
    const char* id;
    const char* nome;
    const char* glyph;
  };

  // a ordem e os nomes da lateral do protótipo (#central .c-nav)
  constexpr Secao kSecoes[] = {
      {"network", "Rede", "wifi"},
      {"bluetooth", "Bluetooth", "bluetooth"},
      {"device", "Dispositivo", "device-laptop"},
      {"screens", "Telas", "device-desktop"},
      {"sound", "Som", "volume"},
      {"mouse", "Mouse", "mouse"},
      {"touchpad", "Touchpad", "hand-finger"},
      {"keyboard", "Teclado", "keyboard"},
      {"shortcuts", "Atalhos", "command"},
      {"wallpaper", "Papel de parede e estilo", "photo"},
      {"appearance", "Personalização", "adjustments-horizontal"},
      {"launcher", "Lançador e busca", "search"},
      {"motor", "Motor e atividade", "books"},
      {"clipboard", "Área de transferência", "clipboard"},
      {"phone", "Celular", "device-mobile"},
      {"power", "Energia", "bolt"},
      {"datetime", "Data, hora e idioma", "clock"},
      {"storage", "Armazenamento", "database"},
      {"capture", "Captura", "camera"},
      {"security", "Privacidade e segurança", "shield-lock"},
      {"vault", "Cofre e chaves", "key"},
      {"about", "Sobre o Norvald", "info-circle"},
  };

  // minúsculas sem acento, para a busca achar "energia" em "Energia" e "area" em "Área"
  std::string dobrar(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
      const auto c = static_cast<unsigned char>(s[i]);
      if (c == 0xC3 && i + 1 < s.size()) {
        const auto d = static_cast<unsigned char>(s[i + 1]) | 0x20; // minúscula do Latin-1
        char base = 0;
        if (d >= 0xA0 && d <= 0xA5) base = 'a';
        else if (d == 0xA7) base = 'c';
        else if (d >= 0xA8 && d <= 0xAB) base = 'e';
        else if (d >= 0xAC && d <= 0xAF) base = 'i';
        else if (d >= 0xB2 && d <= 0xB6) base = 'o';
        else if (d >= 0xB9 && d <= 0xBC) base = 'u';
        if (base != 0) {
          out.push_back(base);
          ++i;
          continue;
        }
      }
      out.push_back(static_cast<char>(std::tolower(c)));
    }
    return out;
  }

} // namespace

NorvaldCentralPanel::NorvaldCentralPanel(ControlCenterServices services, norvald::ContasOnline* contas,
                                         norvald::PapelDoDia* papel)
    : m_svc(services), m_contas(contas), m_papel(papel) {
  if (m_papel != nullptr) {
    // a cor medida chega depois, numa thread; o papel trocado por fora também
    m_papel->aoMudar = [this] {
      if (m_secao == "wallpaper" && m_raiz != nullptr) {
        m_paginaSuja = true;
        PanelManager::instance().refreshPanel("central");
      }
    };
  }
  const norvald::CofreTelaGanchos telaCofre{
      .refazer = [this] { if (m_secao == "vault") papelDepois([] {}); },
      .arrumar = [] { PanelManager::instance().refreshPanel("central"); },
      .focar = [](InputArea* area) { PanelManager::instance().focusArea(area); },
  };
  const norvald::CofreCopiaGanchos copia{
      .copiar = [this](std::string t) {
        return m_svc.clipboard != nullptr && m_svc.clipboard->copySensitiveText(std::move(t));
      },
      .textoCopiado = [this]() -> std::optional<std::string> {
        return m_svc.clipboard != nullptr ? m_svc.clipboard->clipboardText() : std::nullopt;
      },
      .limparCopia = [this] { if (m_svc.clipboard != nullptr) m_svc.clipboard->clearSelection(); },
  };
  m_cofre.ligar(telaCofre, copia);
  m_chaves.ligar(telaCofre, copia);
  redeRegistrarAgente();
}

NorvaldCentralPanel::~NorvaldCentralPanel() {
  *m_vivo = false;
  redeSoltarAgente();
  if (m_papel != nullptr) {
    m_papel->aoMudar = nullptr;
  }
}

void NorvaldCentralPanel::create() {
  const float s = contentScale();
  auto raiz = ui::column({.out = &m_raiz, .align = FlexAlign::Stretch});

  // 22/12: a barra é a das outras janelas (44, nome em Caslon); a busca começa na coluna do texto das páginas
  auto topo = ui::row(
      {.align = FlexAlign::Center, .gap = c4::kE3 * s, .paddingH = norvald::janela::kRespiroBarra * s,
       .height = norvald::janela::kAlturaBarra * s},
      ui::label({.text = "Configurações", .fontSize = e::tTitulo * s, .fontFamily = e::fonteSerifa, .color = e::tinta(),
                 .width = (c4::kLarguraNav + 1 + c4::kE6 - norvald::janela::kRespiroBarra - c4::kE3) * s})
  );
  auto busca = norvald::janela::busca({.placeholder = "Pesquisar nas configurações",
                 .onChange =
                     [this](const std::string& texto) {
                       m_busca = dobrar(texto);
                       m_navSuja = true;
                       // a busca leva para a 1ª seção que bate, como no protótipo
                       if (!m_busca.empty()) {
                         for (const auto& sec : kSecoes) {
                           if (dobrar(sec.nome).find(m_busca) != std::string::npos) {
                             if (m_secao != sec.id) {
                               m_secao = sec.id;
                               m_paginaSuja = true;
                             }
                             break;
                           }
                         }
                       }
                       PanelManager::instance().refreshPanel("central");
                     }}, s);
  busca->setFlexGrow(1.0F);
  busca->setMaxWidth(420 * s);
  topo->addChild(std::move(busca));
  topo->addChild(ui::row({.flexGrow = 1.0F}));
  topo->addChild(norvald::janela::botoes({
      .appId = std::string(janelaAppId()),
      .minimizar = [] { PanelManager::instance().minimizarJanela("central"); },
      .maximizar = [] { PanelManager::instance().alternarMaximizacao("central"); },
      .fechar = [] { PanelManager::instance().closePanelById("central"); },
  }, s, &m_botaoMaximizar));
  raiz->addChild(std::move(topo));
  raiz->addChild(ui::separator({.color = c4::linhaV4(), .thickness = 1.0F, .spacing = 0.0F}));

  // corpo: lateral de 236 com linha à direita | página rolando (padding 20/24 do v4)
  auto corpo = ui::row({.align = FlexAlign::Stretch, .flexGrow = 1.0F});
  // 21/12: a lateral rola (17 seções não cabem na tela do Mac em escala 2; a última saía do painel)
  ScrollView* navRolagem = nullptr;
  corpo->addChild(ui::scrollView({.out = &navRolagem, .scrollbarVisible = false, .viewportPaddingH = c4::kE3 * s,
                                  .viewportPaddingV = c4::kE3 * s, .width = c4::kLarguraNav * s}));
  m_nav = navRolagem->content();
  m_nav->setAlign(FlexAlign::Stretch);
  m_nav->setGap(0.0F);
  corpo->addChild(ui::box({.width = 1.0F, .configure = [](Box& b) { b.setFill(c4::linhaV4()); }}));
  corpo->addChild(ui::scrollView(
      {.out = &m_corpo, .scrollbarVisible = true, .viewportPaddingH = c4::kE6 * s, .viewportPaddingV = c4::kE5 * s,
       .flexGrow = 1.0F}
  ));
  raiz->addChild(std::move(corpo));

  setRoot(std::move(raiz));
  m_navSuja = m_paginaSuja = true;
}

void NorvaldCentralPanel::onJanelaMaximizada(bool maximizada) {
  if (m_botaoMaximizar != nullptr) {
    m_botaoMaximizar->setGlyph(maximizada ? "copy" : "square");
  }
}

void NorvaldCentralPanel::onOpen(std::string_view context) {
  // "settings-open <seção>" e o botão do rápido abrem direto numa seção
  if (!context.empty()) {
    for (const auto& sec : kSecoes) {
      if (context == sec.id) {
        m_secao = sec.id;
      }
    }
  }
  m_busca.clear();
  m_navSuja = m_paginaSuja = true;
  if (m_contas != nullptr) {
    m_contas->listar([this](bool ok, std::vector<norvald::ContaOnline> contas) {
      m_contasLidas = ok ? std::move(contas) : std::vector<norvald::ContaOnline>{};
      m_contasProntas = true;
      if (m_secao == "vault") {
        m_paginaSuja = true;
        PanelManager::instance().refreshPanel("central");
      }
    });
  }
}

void NorvaldCentralPanel::onClose() {
  m_raiz = m_nav = nullptr;
  m_corpo = nullptr;
  m_botaoMaximizar = nullptr;
  m_larguraPagina = 0.0F;
  m_cofre.fechar();
  m_chaves.fechar();
  clearReleasedRoot();
}

void NorvaldCentralPanel::doLayout(Renderer& renderer, float width, float height) {
  if (m_raiz == nullptr) {
    return;
  }
  m_raiz->setSize(width, height);
  m_raiz->layout(renderer);
  // lateral, fio, respiro dos dois lados e a barra de rolagem
  const float pagina = width - (c4::kLarguraNav + 1.0F + 2.0F * c4::kE6 + 8.0F) * contentScale();
  if (std::abs(pagina - m_larguraPagina) >= 1.0F) {
    const bool mudouAperto = paginaEstreita(pagina) != paginaEstreita(m_larguraPagina);
    m_larguraPagina = pagina;
    // o papel de parede mede os cartões ao montar: monta de novo na largura nova; a rede, quando passa do aperto
    if (m_secao == "wallpaper" || (m_secao == "network" && mudouAperto)) {
      m_paginaSuja = true;
      DeferredCall::callLater([] { PanelManager::instance().refreshPanel("central"); });
    }
  }
}

void NorvaldCentralPanel::doUpdate(Renderer& renderer) {
  if (m_raiz == nullptr) {
    return;
  }
  if (m_navSuja) {
    refazerNav();
  }
  if (m_paginaSuja) {
    refazerPagina();
  }
  // miniaturas da página de papel: decodificam fora da linha principal, no tamanho em que aparecem
  for (auto& img : m_imagens) {
    if (!img.pronto && img.imagem != nullptr && !img.caminho.empty()) {
      img.pronto = img.imagem->setSourceFile(renderer, img.caminho,
                                             {.targetSize = img.alvo, .mipmap = true, .blurRadius = img.desfoque});
    }
  }
}

void NorvaldCentralPanel::ir(const std::string& secao) {
  if (secao == m_secao) {
    return;
  }
  m_secao = secao;
  m_navSuja = m_paginaSuja = true;
  PanelManager::instance().refreshPanel("central");
}

void NorvaldCentralPanel::executar(const std::string& comando) {
  if (m_svc.ipc != nullptr) {
    (void)m_svc.ipc->execute(comando);
  }
}

void NorvaldCentralPanel::refazerNav() {
  m_navSuja = false;
  if (m_nav == nullptr) {
    return;
  }
  const float s = contentScale();
  m_nav->clearChildren();
  for (const auto& sec : kSecoes) {
    if (!m_busca.empty() && dobrar(sec.nome).find(m_busca) == std::string::npos) {
      continue;
    }
    const std::string id = sec.id;
    m_nav->addChild(ui::button(
        {.text = sec.nome, .glyph = sec.glyph, .fontSize = e::tCorpo * s, .glyphSize = e::iBotao * s, .controlHeight = 30 * s, .selected = id == m_secao,
         .contentAlign = ButtonContentAlign::Start, .customPalette = c4::navegacao(), .minHeight = 30 * s,
         .paddingV = 0.0F, .paddingH = c4::kE3 * s, .gap = c4::kE3 * s, .radius = 999.0F,
         .onClick = [this, id] { ir(id); },
         // 236 de lateral: "Privacidade e segurança" cabe numa linha (no v4 deixou de quebrar em duas)
         .configure = [s](Button& b) {
           if (b.label() != nullptr) {
             b.label()->setMaxWidth(158 * s);
             b.label()->setMaxLines(1);
           }
         }}
    ));
  }
}

// ── pedaços ─────────────────────────────────────────────────────────────────

std::unique_ptr<Flex> NorvaldCentralPanel::titulo(const std::string& h2, const std::string& desc) {
  return c4::titulo(h2, desc, contentScale());
}

std::unique_ptr<Flex> NorvaldCentralPanel::cartao() {
  return c4::cartao(contentScale());
}

// .c-lin: texto e uma linha menor embaixo à esquerda; o controle entra depois, à direita
std::unique_ptr<Flex> NorvaldCentralPanel::linha(const std::string& texto, const std::string& sub) {
  return c4::linha(texto, sub, contentScale());
}

namespace {

  // separa as linhas de um cartão com a --linha, como o border-bottom do .c-lin
  void juntar(Flex& cartao, std::unique_ptr<Flex> l) {
    if (!cartao.children().empty()) {
      cartao.addChild(ui::separator({.color = c4::linhaV4(), .thickness = 1.0F, .spacing = 0.0F}));
    }
    cartao.addChild(std::move(l));
  }

  std::unique_ptr<Toggle> chave(bool ligado, std::function<void(bool)> aoMudar) {
    return ui::toggle({.checked = ligado, .toggleSize = ToggleSize::Small, .onChange = std::move(aoMudar)});
  }

} // namespace

// ── páginas ─────────────────────────────────────────────────────────────────

void NorvaldCentralPanel::refazerPagina() {
  m_paginaSuja = false;
  if (m_corpo == nullptr) {
    return;
  }
  const float s = contentScale();
  Flex* c = m_corpo->content();
  m_imagens.clear();
  c->clearChildren();
  if (m_secao != "vault") { // sair da página some com o que estava à vista
    m_cofre.fechar();
    m_chaves.fechar();
  }
  c->setAlign(FlexAlign::Stretch);
  c->setGap(norvald::estilo::rBloco * s); // 22/12: régua (entre cartões; era 12)

  if (m_secao == "network") paginaRede(*c);
  else if (m_secao == "bluetooth") paginaBluetooth(*c);
  else if (m_secao == "device") paginaDispositivo(*c);
  else if (m_secao == "screens") paginaTelas(*c);
  else if (m_secao == "sound") paginaSom(*c);
  else if (m_secao == "mouse") paginaMouse(*c);
  else if (m_secao == "touchpad") paginaTouchpad(*c);
  else if (m_secao == "keyboard") paginaTeclado(*c);
  else if (m_secao == "shortcuts") paginaAtalhos(*c);
  else if (m_secao == "wallpaper") paginaPapel(*c);
  else if (m_secao == "appearance") paginaAparencia(*c);
  else if (m_secao == "launcher") paginaLancador(*c);
  else if (m_secao == "motor") paginaMotor(*c);
  else if (m_secao == "clipboard") paginaCopiados(*c);
  else if (m_secao == "phone") paginaCelular(*c);
  else if (m_secao == "power") paginaEnergia(*c);
  else if (m_secao == "datetime") paginaSistema(*c);
  else if (m_secao == "storage") paginaArmazenamento(*c);
  else if (m_secao == "capture") paginaCaptura(*c);
  else if (m_secao == "security") paginaPrivacidade(*c);
  else if (m_secao == "vault") paginaCofre(*c);
  else paginaSobre(*c);
}


namespace {

  std::unique_ptr<Button> dispBotao(const std::string& texto, bool principal, float s, std::function<void()> aoClicar) {
    return ui::button(
        {.text = texto, .fontSize = e::tLegenda * s, .customPalette = c4::botao(principal), .paddingV = e::rGrupo * s,
         .paddingH = e::rGrupo * s, .radius = c4::kRaioLinha * s, .onClick = std::move(aoClicar)}
    );
  }

  int dispPorcento(float v) { return static_cast<int>(std::lround(v * 100.0F)); }

} // namespace

void NorvaldCentralPanel::paginaDispositivo(Flex& c) {
  const float s = contentScale();
  c.addChild(titulo("Dispositivo", "Brilho, luz noturna e o tamanho da casca do Norvald."));

  const auto depois = [this] {
    m_depoisDaAcao.start(std::chrono::milliseconds(400), [this] {
      if (m_raiz != nullptr && m_secao == "device") {
        m_paginaSuja = true;
        PanelManager::instance().refreshPanel("central");
      }
    });
  };

  auto k = cartao();
  // 20/12/2026: este controle muda só a casca (barra, painéis, menus) e se chamava "Tamanho da interface", quase o
  // mesmo nome de Telas › "Tamanho do texto e dos itens", que muda a escala real da tela. Nomes agora distintos.
  // tamanho da casca: 4 passos em vez de deslizante; cada mudança redesenha a casca inteira
  const double atual = m_svc.config != nullptr ? m_svc.config->config().accessibility.uiScale : 1.0;
  auto l = linha("Tamanho da casca", "Barra, painéis e menus do Norvald. O tamanho do texto e dos apps fica em Telas");
  for (const double passo : {0.9, 1.0, 1.1, 1.25}) {
    const bool escolhido = std::abs(atual - passo) < 0.01;
    l->addChild(ui::button(
        {.text = std::to_string(static_cast<int>(std::lround(passo * 100))) + "%", .fontSize = e::tLegenda * s,
         .customPalette = c4::botao(escolhido), .paddingV = e::rGrupo * s, .paddingH = e::rGrupo * s, .radius = c4::kRaioLinha * s,
         .onClick = [this, passo] {
           if (m_svc.config != nullptr) {
             (void)m_svc.config->setOverride({"accessibility", "ui_scale"}, passo);
           }
         }}
    ));
  }
  juntar(*k, std::move(l));
  c.addChild(std::move(k));

  // telas: brilho por tela em 4 passos e a luz noturna
  auto telas = cartao();
  if (m_svc.brightness != nullptr) {
    for (const auto& d : m_svc.brightness->displays()) {
      std::string sub = d.logicalWidth > 0
                            ? std::to_string(d.logicalWidth) + " × " + std::to_string(d.logicalHeight)
                            : std::string("Resolução não informada");
      sub += d.controllable ? " · brilho " + std::to_string(dispPorcento(d.brightness)) + "%" : " · brilho fixo";
      auto lt = linha(d.label.empty() ? d.id : d.label, sub);
      if (d.controllable) {
        const std::string id = d.id;
        for (const float passo : {0.25F, 0.5F, 0.75F, 1.0F}) {
          const bool escolhido = std::abs(d.brightness - passo) < 0.125F;
          lt->addChild(dispBotao(std::to_string(dispPorcento(passo)) + "%", escolhido, s, [this, id, passo, depois] {
            if (m_svc.brightness != nullptr) {
              m_svc.brightness->setBrightness(id, passo);
            }
            depois();
          }));
        }
      }
      juntar(*telas, std::move(lt));
    }
  }
  if (telas->children().empty()) {
    juntar(*telas, linha("Tela", "O sistema não informou o brilho das telas"));
  }
  if (m_svc.config != nullptr) {
    const bool noturna = m_svc.config->config().nightlight.enabled;
    auto ln = linha("Luz noturna", "Deixa a tela mais quente à noite");
    ln->addChild(chave(noturna, [this](bool on) {
      if (m_svc.config != nullptr) {
        (void)m_svc.config->setOverride({"nightlight", "enabled"}, on);
      }
    }));
    juntar(*telas, std::move(ln));
  }
  c.addChild(std::move(telas));

  // som: volume e mudo da saída e da entrada, e a escolha do aparelho padrão
  // 18/12/2026: o som ganhou página própria (central_pagina_som.cpp)

  // teclado: o layout em uso; trocar só aparece quando há mais de um
  if (m_svc.platform != nullptr && m_svc.platform->hasKeyboardLayoutBackend()) {
    auto teclado = cartao();
    const auto nomes = m_svc.platform->keyboardLayoutNames();
    std::string atualNome = m_svc.platform->currentKeyboardLayoutName();
    auto lk = linha("Teclado", atualNome.empty() ? "Layout não informado" : atualNome);
    if (nomes.size() > 1) {
      lk->addChild(dispBotao("Trocar", false, s, [this, depois] {
        if (m_svc.platform != nullptr) {
          (void)m_svc.platform->cycleKeyboardLayout();
        }
        depois();
      }));
    }
    juntar(*teclado, std::move(lk));
    c.addChild(std::move(teclado));
  } else {
    // 20/12/2026: no Wayfire não há backend de layout e a linha acima nunca aparecia; o teclado tem página própria
    auto teclado = cartao();
    auto lk = linha("Teclado", "Layout, repetição das teclas e atalhos");
    lk->addChild(dispBotao("Abrir", false, s, [this] { ir("keyboard"); }));
    juntar(*teclado, std::move(lk));
    c.addChild(std::move(teclado));
  }
}

namespace {

  // fileira de botões de escolha única (como os passos do tamanho da interface); o escolhido leva o destaque
  std::unique_ptr<Flex> papelOpcoes(
      float s, const std::vector<std::pair<std::string, bool>>& itens, const std::function<void(std::size_t)>& aoEscolher
  ) {
    auto fila = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s});
    for (std::size_t i = 0; i < itens.size(); ++i) {
      fila->addChild(ui::button(
          {.text = itens[i].first, .fontSize = e::tLegenda * s, .customPalette = c4::botao(itens[i].second),
           .paddingV = e::rGrupo * s, .paddingH = e::rGrupo * s, .radius = c4::kRaioLinha * s, .onClick = [aoEscolher, i] { aoEscolher(i); }}
      ));
    }
    return fila;
  }



  void papelAtualizar() { PanelManager::instance().refreshPanel("central"); }

} // namespace

// paginaPapel: em central_pagina_papel.cpp (15/12/2026)

void NorvaldCentralPanel::paginaAparencia(Flex& c) {
  const float s = contentScale();
  c.addChild(titulo("Personalização", "Dock, barra e vidro."));
  if (m_svc.config == nullptr) return;
  const auto& cfg = m_svc.config->config();
  const auto& dock = cfg.dock;
  const auto atualizar = [this] {
    m_paginaSuja = true;
    papelAtualizar();
  };

  auto k = cartao();
  // um passo dá o efeito na hora, sem controle deslizante (como o tamanho da interface)
  auto ltam = linha("Tamanho dos ícones do dock", "Em pixels, antes do tamanho da interface");
  std::vector<std::pair<std::string, bool>> tamanhos;
  static constexpr int passosIcone[] = {36, 48, 56, 64, 80};
  for (const int px : passosIcone) {
    tamanhos.emplace_back(std::to_string(px), dock.iconSize == px);
  }
  ltam->addChild(papelOpcoes(s, tamanhos, [this, atualizar](std::size_t i) {
    (void)m_svc.config->setOverride({"dock", "icon_size"}, static_cast<std::int64_t>(passosIcone[i]));
    atualizar();
  }));
  juntar(*k, std::move(ltam));

  auto lamp = linha("Dock amplia os ícones", "Os ícones crescem quando o mouse passa por cima");
  lamp->addChild(chave(dock.magnification, [this, atualizar](bool on) {
    (void)m_svc.config->setOverride({"dock", "magnification"}, on);
    atualizar();
  }));
  juntar(*k, std::move(lamp));

  if (dock.magnification) {
    auto lforca = linha("Força da ampliação", "Quanto o ícone sob o mouse cresce");
    static constexpr double passosAmpliacao[] = {1.25, 1.45, 1.65, 1.85};
    std::vector<std::pair<std::string, bool>> forcas;
    const char* nomes[] = {"Leve", "Normal", "Forte", "Máxima"};
    for (std::size_t i = 0; i < 4; ++i) {
      forcas.emplace_back(nomes[i], std::abs(dock.magnificationScale - passosAmpliacao[i]) < 0.03);
    }
    lforca->addChild(papelOpcoes(s, forcas, [this, atualizar](std::size_t i) {
      (void)m_svc.config->setOverride({"dock", "magnification_scale"}, passosAmpliacao[i]);
      atualizar();
    }));
    juntar(*k, std::move(lforca));
  }

  // 14/12: o protótipo chama de "prateleira" a gaveta lateral; aqui é o dock. Inteligente = some com janela aberta
  auto lesc = linha("Dock se esconde", "Inteligente: some quando há janela aberta e volta na área vazia");
  lesc->addChild(papelOpcoes(s,
                             {{"Nunca", !dock.autoHide && !dock.smartAutoHide},
                              {"Inteligente", dock.smartAutoHide && !dock.autoHide},
                              {"Sempre", dock.autoHide}},
                             [this, atualizar](std::size_t i) {
                               (void)m_svc.config->setOverrides(
                                   {{{"dock", "auto_hide"}, i == 2}, {{"dock", "smart_auto_hide"}, i == 1}}
                               );
                               atualizar();
                             }));
  juntar(*k, std::move(lesc));
  c.addChild(std::move(k));

  auto k2 = cartao();
  const BarConfig* barra = cfg.bars.empty() ? nullptr : &cfg.bars.front();
  if (barra != nullptr) {
    const std::string nomeBarra = barra->name;
    auto lb = linha("Barra de cima se esconde", "Aparece de novo quando o mouse chega à borda");
    lb->addChild(chave(barra->isAutoHideEnabled(), [this, atualizar, nomeBarra](bool on) {
      (void)m_svc.config->setOverrides(
          {{{"bar", nomeBarra, "auto_hide"}, on}, {{"bar", nomeBarra, "smart_auto_hide"}, false}}
      );
      atualizar();
    }));
    juntar(*k2, std::move(lb));
  }
  // o protótipo liga os dois: desligar economiza a placa de vídeo
  // 20/12/2026: o botão grava a opção, mas quem desfoca atrás da barra e do dock é o compositor, pelo protocolo
  // ext-background-effect-v1, que o Wayfire 0.9 não oferece (conferência C, achado 11). Sem o protocolo a chave não
  // faz nada e some; a opção continua no config, e a chave volta sozinha num compositor que ofereça o protocolo.
  auto* conexao = PanelManager::instance().wayland();
  const bool compositorDesfoca = conexao != nullptr && conexao->extension<BackgroundEffectGlobals>().hasBlur();
  if (compositorDesfoca) {
    const bool vidro = dock.compositorBlur && (barra == nullptr || barra->compositorBlur);
    auto lv = linha("Vidro e desfoque", "Desligar economiza a placa de vídeo");
    lv->addChild(chave(vidro, [this, atualizar, nome = barra != nullptr ? barra->name : std::string()](bool on) {
      std::vector<std::pair<std::vector<std::string>, ConfigOverrideValue>> mudancas{{{"dock", "compositor_blur"}, on}};
      if (!nome.empty()) {
        mudancas.push_back({{"bar", nome, "compositor_blur"}, on});
      }
      (void)m_svc.config->setOverrides(mudancas);
      atualizar();
    }));
    juntar(*k2, std::move(lv));
  }
  c.addChild(std::move(k2));
}

// 14/12: o lançador é o nosso (lancador_panel); as opções da Noctalia (largura, grade, layout) não valem para ele,
// então a página só explica como usar. Ajustes de verdade entram quando o lançador tiver o que ajustar.
namespace {

  // tecla desenhada (22/12/2026): o atalho em texto corrido ficava perdido no meio da frase
  std::unique_ptr<Flex> teclaDesenhada(const std::string& texto, float s) {
    return ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center, .paddingV = 2 * s, .paddingH = e::rGrupo * s,
                    .radius = 5 * s, .border = e::fio(0.18F, 0.24F), .borderWidth = 1.0F},
                   ui::label({.text = texto, .fontSize = e::tLegenda * s, .color = e::tinta2(), .maxLines = 1}));
  }

  // ficha com teclas à direita: a ficha do padrão não tem espaço para elas, então entram na própria linha dela
  std::unique_ptr<Flex> fichaComTeclas(const std::string& glifo, const std::string& titulo, const std::string& detalhe,
                                       const std::vector<std::string>& teclas, float s) {
    auto f = norvald::padroes::ficha(glifo, titulo, detalhe, s);
    for (const auto& t : teclas) {
      f->addChild(teclaDesenhada(t, s));
    }
    return f;
  }

} // namespace

void NorvaldCentralPanel::paginaLancador(Flex& c) {
  const float s = contentScale();
  c.addChild(titulo("Lançador e busca", "Apps, documentos dos trabalhos e contas, num lugar só."));
  auto lista = ui::column({.align = FlexAlign::Stretch, .gap = e::rGrupo * s});
  lista->addChild(fichaComTeclas("command", "Abrir", "Ou pare o mouse na hora, no meio da barra", {"Super", "Alt Espaço"}, s));
  // 20/12/2026: o "/m" e o "=" foram cortados em 18/12 (R7); a busca é uma só e a conta aparece sozinha
  lista->addChild(norvald::padroes::ficha("apps", "Sem digitar", "Os apps do dock, na ordem do dock", s));
  lista->addChild(norvald::padroes::ficha("file-text", "Documentos", "Digite um termo: documentos dos trabalhos junto dos apps", s));
  lista->addChild(norvald::padroes::ficha("calculator", "Contas", "Escreva 2+2 e a resposta aparece", s));
  lista->addChild(fichaComTeclas("keyboard", "Teclas", "Escolher, abrir e fechar", {"↑ ↓", "Enter", "Esc"}, s));
  c.addChild(std::move(lista));
}

namespace {

  // pasta curta para a linha: troca o HOME por ~
  std::string motorPastaCurta(const std::string& pasta) {
    const char* home = std::getenv("HOME");
    if (home != nullptr && *home != '\0' && pasta.starts_with(home)) {
      return "~" + pasta.substr(std::string_view(home).size());
    }
    return pasta;
  }

} // namespace

void NorvaldCentralPanel::paginaMotor(Flex& c) {
  const float s = contentScale();
  // /trabalhos é o único endpoint de leitura com a lista; sem ele não há progresso nem pausa para mostrar
  const auto agora = std::chrono::steady_clock::now();
  if (m_svc.httpClient != nullptr && !m_motorEmVoo && agora - m_motorQuando > std::chrono::seconds(5)) {
    m_motorEmVoo = true;
    m_motorQuando = agora;
    HttpRequest req;
    req.url = "http://127.0.0.1:8794/trabalhos";
    auto vivo = std::weak_ptr<bool>(m_vivo);
    m_svc.httpClient->request(std::move(req), [this, vivo](HttpResponse res) {
      auto t = vivo.lock();
      if (t == nullptr || !*t) {
        return;
      }
      m_motorEmVoo = false;
      std::vector<std::pair<std::string, std::string>> lista;
      const bool noAr = res.transportOk && res.status == 200;
      if (noAr) {
        const auto j = nlohmann::json::parse(res.body, nullptr, false);
        if (j.is_array()) {
          for (const auto& it : j) {
            if (it.is_object()) {
              lista.emplace_back(it.value("nome", ""), it.value("raiz", ""));
            }
          }
        }
      }
      // só redesenha se algo mudou, senão o pedido de 5 em 5 s viraria um laço de refresh
      const bool mudou = !m_motorLido || noAr != m_motorNoAr || lista != m_motorTrabalhos;
      m_motorLido = true;
      m_motorNoAr = noAr;
      m_motorTrabalhos = std::move(lista);
      if (mudou && m_secao == "motor") {
        m_paginaSuja = true;
        PanelManager::instance().refreshPanel("central");
      }
    });
  }

  c.addChild(titulo("Motor e atividade", "O motor lê as pastas adotadas, sem nada sair da máquina."));

  // 22/12/2026: estado e pastas viram fichas (antes: linhas de texto em cartão)
  using norvald::padroes::Tom;
  std::string estado = "Verificando…";
  std::string sub = "Porta local 127.0.0.1:8794";
  Tom tom = Tom::Neutro;
  if (m_motorLido) {
    estado = m_motorNoAr ? "Motor rodando" : "Motor parado";
    tom = m_motorNoAr ? Tom::Feito : Tom::Atencao;
    sub = m_motorNoAr ? "Vigiando " + std::to_string(m_motorTrabalhos.size()) +
                            (m_motorTrabalhos.size() == 1 ? " pasta adotada" : " pastas adotadas")
                      : "O serviço do motor não respondeu na porta local";
  }
  auto fichas = ui::column({.align = FlexAlign::Stretch, .gap = e::rGrupo * s});
  fichas->addChild(norvald::padroes::ficha(m_motorNoAr ? "circle-check" : "alert-triangle", estado, sub, s, tom));
  fichas->addChild(norvald::padroes::ficha("lock", "Leitura local", "Os documentos ficam no disco; o motor nunca lê o Google Drive", s));
  c.addChild(std::move(fichas));

  if (m_motorNoAr && !m_motorTrabalhos.empty()) {
    auto pastas = ui::column({.align = FlexAlign::Stretch, .gap = e::rGrupo * s});
    for (const auto& [nome, raiz] : m_motorTrabalhos) {
      pastas->addChild(norvald::padroes::ficha("folder", nome, motorPastaCurta(raiz), s));
    }
    c.addChild(std::move(pastas));
  }
  // do protótipo, sem serviço por trás: progresso da leitura, Pausar, núcleos e teto de memória, "Pedido primeiro"
}

namespace {

  // texto de uma linha só e curto; corta em fronteira de caractere UTF-8
  std::string copiadosResumo(const std::string& bruto, std::size_t limite) {
    std::string t;
    bool espaco = false;
    for (const char ch : bruto) {
      if (ch == ' ' || ch == '\n' || ch == '\t' || ch == '\r') {
        espaco = !t.empty();
        continue;
      }
      if (espaco) {
        t.push_back(' ');
        espaco = false;
      }
      t.push_back(ch);
    }
    if (t.size() <= limite) {
      return t;
    }
    std::size_t fim = limite;
    while (fim > 0 && (static_cast<unsigned char>(t[fim]) & 0xC0) == 0x80) {
      --fim;
    }
    return t.substr(0, fim) + "…";
  }

} // namespace

void NorvaldCentralPanel::paginaCopiados(Flex& c) {
  const float s = contentScale();
  c.addChild(titulo("Área de transferência", "O que você copiou. Clique num item para copiar de novo."));

  ClipboardService* cb = m_svc.clipboard;
  auto k = cartao();
  if (cb == nullptr || !cb->isAvailable()) {
    juntar(*k, linha("Histórico indisponível", "A área de transferência da sessão não está ligada à casca"));
  } else if (cb->history().empty()) {
    juntar(*k, linha("Nada copiado ainda", "O que você copiar aparece aqui"));
  } else {
    constexpr std::size_t kMaxItens = 8;
    const auto& hist = cb->history();
    for (std::size_t i = 0; i < hist.size() && i < kMaxItens; ++i) {
      const auto& it = hist[i];
      const std::string texto = it.isImage() ? "Imagem" : copiadosResumo(it.textPreview, 70);
      auto l = linha(texto.empty() ? "(vazio)" : texto, it.pinned ? "Fixado" : "");
      l->addChild(ui::button(
          {.text = "Copiar", .fontSize = e::tLegenda * s, .customPalette = c4::botao(false), .paddingV = e::rGrupo * s,
           .paddingH = e::rBloco * s, .radius = c4::kRaioLinha * s, .onClick = [this, i] {
             ClipboardService* svc = m_svc.clipboard;
             // o histórico muda entre o desenho e o clique: confere o índice
             if (svc != nullptr && i < svc->history().size() && svc->ensureEntryLoaded(i)) {
               (void)svc->copyEntry(svc->history()[i]);
             }
           }}
      ));
      juntar(*k, std::move(l));
    }
  }
  c.addChild(std::move(k));

  if (cb != nullptr && !cb->history().empty()) {
    // o painel da Noctalia pede confirmação aqui; o segundo clique faz o mesmo papel
    auto kl = cartao();
    auto l = linha("Limpar histórico", m_copiadosConfirma ? "Isto apaga o que não está fixado" : "Os itens fixados ficam");
    l->addChild(ui::button(
        {.text = m_copiadosConfirma ? "Confirmar limpar" : "Limpar", .fontSize = e::tLegenda * s,
         .customPalette = c4::botao(m_copiadosConfirma), .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s,
         .radius = c4::kRaioLinha * s, .onClick = [this] {
           if (!m_copiadosConfirma) {
             m_copiadosConfirma = true;
           } else {
             m_copiadosConfirma = false;
             if (m_svc.clipboard != nullptr) {
               m_svc.clipboard->clearUnpinnedHistory();
             }
           }
           m_paginaSuja = true;
           PanelManager::instance().refreshPanel("central");
         }}
    ));
    juntar(*kl, std::move(l));
    c.addChild(std::move(kl));
  } else {
    m_copiadosConfirma = false;
  }

  auto kc = cartao();
  const bool manter = m_svc.config != nullptr && m_svc.config->config().shell.clipboardKeepFromClosedApps;
  auto lm = linha("Manter o último copiado", "Se o app fechar, o que você copiou nele continua para colar");
  lm->addChild(chave(manter, [this](bool on) {
    if (m_svc.config != nullptr) {
      (void)m_svc.config->setOverride({"shell", "clipboard_keep_from_closed_apps"}, on);
    }
  }));
  juntar(*kc, std::move(lm));
  // não é ajuste: o serviço já faz isso (selection com dica de gerenciador de senhas não entra no histórico)
  juntar(*kc, linha("Senhas ficam de fora", "O que vem de gerenciador de senhas cola, mas não entra na lista"));
  c.addChild(std::move(kc));
  // do protótipo, sem serviço por trás: selo "confere nos documentos" do motor e fixar pela lista
}

namespace {

  struct CelularAparelho {
    std::string nome;
    std::string estado;
  };

  // lê `kdeconnect-cli -l`; sem o comando, devolve nullopt (o KDE Connect não está instalado)
  std::optional<std::vector<CelularAparelho>> celularListar() {
    if (!process::commandExists("kdeconnect-cli")) {
      return std::nullopt;
    }
    // espera curta: roda ao desenhar a página, então não pode travar a casca
    const auto r = process::runSyncWithTimeout({"kdeconnect-cli", "-l"}, std::chrono::milliseconds(800));
    std::vector<CelularAparelho> saida;
    std::size_t ini = 0;
    while (ini < r.out.size()) {
      auto fim = r.out.find('\n', ini);
      if (fim == std::string::npos) {
        fim = r.out.size();
      }
      const std::string ln = r.out.substr(ini, fim - ini);
      ini = fim + 1;
      // formato: "- Nome: id (paired and reachable)"
      if (!ln.starts_with("- ")) {
        continue;
      }
      const auto doisPontos = ln.find(": ");
      const auto abre = ln.rfind('(');
      if (doisPontos == std::string::npos || abre == std::string::npos) {
        continue;
      }
      const std::string raw = ln.substr(abre + 1, ln.find(')', abre) - abre - 1);
      std::string estado = "Disponível para parear";
      if (raw == "paired and reachable") estado = "Pareado e conectado";
      else if (raw == "paired") estado = "Pareado, fora de alcance";
      saida.push_back({ln.substr(2, doisPontos - 2), estado});
    }
    return saida;
  }

  using Linhas = std::vector<std::pair<std::string, std::string>>;

  // "2 h 15 min" a partir de segundos; vazio se o UPower não estimou
  std::string energiaDuracao(std::int64_t seg) {
    if (seg <= 0) return "";
    const auto min = seg / 60;
    return min >= 60 ? std::to_string(min / 60) + " h " + std::to_string(min % 60) + " min" : std::to_string(min) + " min";
  }

  std::string energiaNumero(double v, int casas) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.*f", casas, v);
    return buf;
  }

  Linhas energiaLinhasBateria(UPowerService* up) {
    Linhas out;
    if (up == nullptr || !up->state().isPresent) return out;
    const auto& st = up->state();
    if (st.state == BatteryState::Discharging && !energiaDuracao(st.timeToEmpty).empty()) {
      out.emplace_back("Tempo restante", "Umas " + energiaDuracao(st.timeToEmpty) + " de uso");
    } else if (st.state == BatteryState::Charging && !energiaDuracao(st.timeToFull).empty()) {
      out.emplace_back("Para carregar", energiaDuracao(st.timeToFull));
    } else if (st.state == BatteryState::FullyCharged) {
      out.emplace_back("Bateria", "Carregada");
    }
    if (st.energyRate > 0.05) {
      out.emplace_back("Consumo agora", energiaNumero(st.energyRate, 1) + " W");
    }
    // saúde = capacidade atual sobre a de fábrica; só aparece quando o UPower informa os dois
    if (const auto* d = up->defaultSystemBattery(); d != nullptr) {
      if (const auto h = d->healthPercent(); h.has_value()) {
        out.emplace_back(
            "Saúde da bateria",
            energiaNumero(*h, 0) + "% da capacidade de fábrica (" + energiaNumero(d->energyFull, 1) + " de " +
                energiaNumero(d->energyFullDesign, 1) + " Wh)"
        );
      }
    }
    return out;
  }

  std::string energiaTempo(double seg) {
    const auto s = static_cast<std::int64_t>(std::lround(seg));
    if (s >= 60 && s % 60 == 0) return std::to_string(s / 60) + " min";
    return std::to_string(s) + " s";
  }

  Linhas energiaLinhasOciosidade(ConfigService* cfg) {
    Linhas out;
    if (cfg == nullptr) return out;
    for (const auto& b : cfg->config().idle.behaviors) {
      if (!b.enabled || b.timeoutSeconds <= 0.0) continue;
      std::string acao = b.action;
      if (acao == "lock") acao = "bloqueia a tela";
      else if (acao == "screen_off") acao = "apaga a tela";
      else if (acao == "suspend") acao = "suspende";
      else if (acao == "lock_and_suspend") acao = "bloqueia e suspende";
      else if (acao == "command") acao = "roda um comando seu";
      out.emplace_back(
          "Parado por " + energiaTempo(b.timeoutSeconds), acao.empty() ? b.name : acao
      );
    }
    return out;
  }

} // namespace

void NorvaldCentralPanel::paginaCelular(Flex& c) {
  const float s = contentScale();
  c.addChild(titulo("Celular", "Pelo KDE Connect, na mesma rede."));

  const auto aparelhos = celularListar();
  if (!aparelhos.has_value()) {
    // 22/12/2026: faixa de atenção no lugar do cartão de texto
    c.addChild(norvald::padroes::aviso(norvald::padroes::Tom::Atencao, "KDE Connect não está instalado",
                                       "Instale o KDE Connect aqui e no celular para parear", s));
    return;
  }
  auto k = cartao();
  if (aparelhos->empty()) {
    juntar(*k, linha("Nenhum celular encontrado", "Abra o KDE Connect no celular, na mesma rede Wi-Fi"));
  } else {
    for (const auto& a : *aparelhos) {
      auto l = linha(a.nome, a.estado);
      l->addChild(ui::glyph({.glyph = "device-mobile", .glyphSize = e::iLista * s,
                             .color = a.estado.starts_with("Pareado e") ? c4::cobreA() : c4::terciario()}));
      juntar(*k, std::move(l));
    }
  }
  c.addChild(std::move(k));
  // do protótipo, sem integração: Tocar, Mandar arquivo/copiado, Ver fotos novas, avisos do celular e área junta
}

void NorvaldCentralPanel::paginaCofre(Flex& c) {
  const float s = contentScale();
  c.addChild(titulo("Cofre e chaves", "Chaves de API, senhas e contas num lugar só."));

  auto abas = ui::row({.align = FlexAlign::Center, .gap = norvald::estilo::rColado * s});
  const auto aba = [&](const char* nome, const char* id) {
    abas->addChild(ui::button({.text = nome, .fontSize = norvald::estilo::tCorpo * s, .selected = m_abaCofre == id,
                               .customPalette = c4::navegacao(), .paddingV = norvald::estilo::rGrupo * s,
                               .paddingH = norvald::estilo::rBloco * s, .radius = 999.0F, .onClick = [this, id] {
                                 if (m_abaCofre != id) {
                                   m_abaCofre = id;
                                   m_chaves.recolher();
                                   m_cofre.fechar();
                                   papelDepois([] {});
                                 }
                               }}));
  };
  aba("Chaves de API", "chave");
  aba("Senhas", "senha");
  aba("Apps", "app");
  aba("Histórico", "historico");
  aba("Contas", "contas");
  aba("Do sistema", "sistema");
  c.addChild(std::move(abas));
  if (m_abaCofre != "contas" && m_abaCofre != "sistema") {
    m_chaves.preencher(c, m_abaCofre, s);
    return;
  }
  if (m_abaCofre == "sistema") {
    m_cofre.preencher(c, s);
    return;
  }

  norvald::contasPaginaPreencher(c, {
      .servico = m_contas,
      .contas = &m_contasLidas,
      .prontas = m_contasProntas,
      .estado = &m_contasEstado,
      .escala = s,
      .refazer = [this] { papelDepois([] {}); },
      .reler = [this] {
        if (m_contas == nullptr) { papelDepois([] {}); return; }
        m_contas->listar([this, vivo = std::weak_ptr<bool>(m_vivo)](bool ok, std::vector<norvald::ContaOnline> v) {
          const auto alive = vivo.lock();
          if (!alive || !*alive) { return; }
          m_contasLidas = ok ? std::move(v) : std::vector<norvald::ContaOnline>{};
          m_contasProntas = true;
          papelDepois([] {});
        });
      },
      .saiu = [] { PanelManager::instance().closePanelById("central"); },
  });

  auto k2 = cartao();
  juntar(*k2, linha("O motor nunca lê o Google Drive", "Agenda e Tarefas usam a conta; os documentos ficam no disco"));
  c.addChild(std::move(k2));
}

namespace {

  // primeira linha útil de um arquivo do /proc ou /sys; vazio se não existir
  std::string sobreLerLinha(const char* caminho) {
    std::ifstream f(caminho);
    std::string l;
    std::getline(f, l);
    return l;
  }

  // valor de CHAVE="valor" no /etc/os-release
  std::string sobreOsRelease(const std::string& chave) {
    std::ifstream f("/etc/os-release");
    std::string l;
    const std::string pre = chave + "=";
    while (std::getline(f, l)) {
      if (l.rfind(pre, 0) == 0) {
        auto v = l.substr(pre.size());
        if (v.size() >= 2 && v.front() == '"') v = v.substr(1, v.size() - 2);
        return v;
      }
    }
    return "";
  }

  // MemTotal/MemAvailable em MB; lido na hora porque custa um arquivo de texto pequeno
  struct MaquinaMemoria {
    std::uint64_t totalMb = 0;
    std::uint64_t usadaMb = 0;
  };

  MaquinaMemoria maquinaMemoria() {
    std::ifstream f("/proc/meminfo");
    std::string k;
    std::uint64_t kb = 0, total = 0, disp = 0;
    std::string un;
    while (f >> k >> kb >> un) {
      if (k == "MemTotal:") total = kb;
      else if (k == "MemAvailable:") disp = kb;
    }
    return {total / 1024, total > disp ? (total - disp) / 1024 : 0};
  }

  std::string maquinaGb(std::uint64_t mb) { return energiaNumero(static_cast<double>(mb) / 1024.0, 1) + " GB"; }

} // namespace

void NorvaldCentralPanel::paginaSobre(Flex& c) {
  std::string nome = sobreOsRelease("PRETTY_NAME");
  c.addChild(titulo("Sobre o Norvald", "Versão do sistema e da máquina."));

  // 22/12/2026: dois chaveValor, cada um com título pequeno (antes: pares em linhas de texto)
  const float s = contentScale();
  const auto subtitulo = [&](const std::string& texto) {
    return ui::label({.text = texto, .fontSize = e::tLegenda * s, .fontWeight = FontWeight::Normal, .color = e::tinta3(),
                      .maxLines = 1});
  };
  // 20/12/2026 (decisão 11 de 18/12): a casca é do Norvald; a base Noctalia (MIT) fica num crédito pequeno
  std::string casca = "Norvald";
  if (!noctalia::build_info::version().empty()) {
    casca += " · " + std::string(noctalia::build_info::version());
    if (!noctalia::build_info::revision().empty()) casca += " (" + std::string(noctalia::build_info::revision()) + ")";
  }
  c.addChild(subtitulo("Sistema"));
  c.addChild(norvald::padroes::chaveValor({{"Norvald OS", nome.empty() ? "Linux" : nome},
                                           {"Casca", casca},
                                           {"Crédito", "Parte da casca vem do Noctalia, licença MIT"}},
                                          s));

  std::vector<std::pair<std::string, std::string>> maq;
  const std::string modelo = sobreLerLinha("/sys/class/dmi/id/product_name");
  const std::string fab = sobreLerLinha("/sys/class/dmi/id/sys_vendor");
  if (!modelo.empty()) maq.emplace_back("Máquina", fab.empty() ? modelo : fab + " " + modelo);
  maq.emplace_back("Processador", cpuModelName());
  const auto mem = maquinaMemoria();
  if (mem.totalMb > 0) maq.emplace_back("Memória", maquinaGb(mem.totalMb));
  const std::string gpu = gpuLabel();
  if (!gpu.empty()) maq.emplace_back("Vídeo", gpu);
  c.addChild(subtitulo("Máquina"));
  c.addChild(norvald::padroes::chaveValor(maq, s));
  // atualizações, fotos do sistema e modo técnico do protótipo ainda não têm recurso por trás: ficam fora
}

void NorvaldCentralPanel::paginaPrivacidade(Flex& c) {
  const float s = contentScale();
  c.addChild(titulo("Privacidade e segurança", "O que o sistema guarda e quem pode mexer."));

  const bool temCfg = m_svc.config != nullptr;
  const auto& lock = temCfg ? m_svc.config->config().lockscreen : LockscreenConfig{};
  auto k = cartao();
  if (temCfg) {
    auto l = linha("Bloqueio de tela", "A tela de bloqueio do Norvald, com senha");
    l->addChild(chave(lock.enabled, [this](bool on) {
      (void)m_svc.config->setOverride({"lockscreen", "enabled"}, on);
      m_paginaSuja = true;
      PanelManager::instance().refreshPanel("central");
    }));
    juntar(*k, std::move(l));
    auto l2 = linha("Bloquear ao suspender", "Pede a senha quando você voltar da suspensão ou abrir a tampa");
    l2->addChild(chave(lock.lockBeforeSuspend, [this](bool on) {
      (void)m_svc.config->setOverride({"lockscreen", "lock_before_suspend"}, on);
      m_paginaSuja = true;
      PanelManager::instance().refreshPanel("central");
    }));
    juntar(*k, std::move(l2));
    if (lock.allowEmptyPassword) {
      auto la = linha("Senha vazia liberada", "Qualquer pessoa na frente da tela desbloqueia");
      la->addChild(ui::glyph({.glyph = "alert-triangle", .glyphSize = e::iBotao * s, .color = e::ambar()}));
      juntar(*k, std::move(la));
    }
    if (lock.gracePeriodSeconds > 0) {
      auto lg = linha("Desbloqueio sem senha", "Por " + std::to_string(lock.gracePeriodSeconds) + " s depois de bloquear, qualquer tecla destrava");
      lg->addChild(ui::glyph({.glyph = "alert-triangle", .glyphSize = e::iBotao * s, .color = e::ambar()}));
      juntar(*k, std::move(lg));
    }
  }
  c.addChild(std::move(k));

  // atalhos para as páginas que já guardam o resto da história
  auto k2 = cartao();
  auto lc = linha("Cofre e chaves", "Chaves de API, senhas e contas conectadas");
  lc->addChild(ui::button({.text = "Abrir", .fontSize = e::tLegenda * s, .customPalette = c4::botao(false), .paddingV = e::rGrupo * s,
                           .paddingH = e::rBloco * s, .radius = c4::kRaioLinha * s, .onClick = [this] { ir("vault"); }}));
  juntar(*k2, std::move(lc));
  juntar(*k2, linha("O motor lê só o disco", "Documentos das pastas adotadas; nunca o Google Drive, e nada sai da máquina"));
  c.addChild(std::move(k2));
  // microfone/câmera em uso, senha de usuário e permissões por app não têm serviço no shell: ficam fora
}
