#include "shell/norvald/prateleira_panel.h"

#include "net/url_open.h"
#include "render/scene/input_area.h"
#include "shell/norvald/armazenamento_pastas.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/arquivos_escolha.h"
#include "shell/norvald/ficha_documento.h"
#include "shell/norvald/prateleira_dnd.h"
#include "shell/norvald/prateleira_lista.h"
#include "shell/norvald/prateleira_transito.h"
#include "shell/norvald/relevo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/panel/panel_manager.h"
#include "shell/wayland/clipboard_service.h"
#include "core/deferred_call.h"
#include "ui/builders.h"
#include "ui/controls/scroll_view.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>

namespace e = norvald::estilo;
namespace fs = std::filesystem;

namespace {
  // régua v4: texto a 20 px da borda do painel, 8 entre linhas, 12 entre blocos
  constexpr float kPad = norvald::PrateleiraArrasto::kBase;
  constexpr std::size_t kRecentes = 6;
  constexpr std::size_t kCopias = 2;
  constexpr float kFichaL = 32.0F;
  constexpr float kFichaA = 38.0F;
  constexpr std::uint32_t kEsc = 0xff1b;
  NorvaldPrateleiraPanel* s_atual = nullptr;

  // o que foi copiado, numa linha só; vazio se não serve para a lista
  std::string umaLinha(const ClipboardEntry& x) {
    if (x.isImage() || x.textPreview.empty() || x.textPreview.starts_with("file://")) return {};
    std::string t = x.textPreview;
    std::ranges::replace_if(t, [](char ch) { return ch == '\n' || ch == '\r' || ch == '\t'; }, ' ');
    const auto comeco = t.find_first_not_of(' ');
    return comeco == std::string::npos ? std::string{} : t.substr(comeco);
  }

} // namespace

NorvaldPrateleiraPanel::NorvaldPrateleiraPanel(ControlCenterServices services) : m_svc(services) {
  ler();
  s_atual = this;
  m_arrasto.fazer = [this](norvald::DestinoArrasto d, const std::vector<std::string>& arquivos) {
    return norvald::PrateleiraAcoes::fazer(d, arquivos, norvald::PrateleiraAcoes::Guardar::Copiar, m_svc.platform,
                                           [vivo = m_vivo, this](const std::string& frase) { if (*vivo) avisar(frase); });
  };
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
  m_fecha.start(std::chrono::milliseconds(ms), [this] {
    if (!m_dentro) PanelManager::instance().closePanelById("prateleira"); // com o mouse em cima, só quando ele sair
  });
}

// sair da gaveta fecha (o protótipo espera 450 ms, para não fechar num tremor do mouse)
void NorvaldPrateleiraPanel::onPonteiro(bool dentro) {
  m_dentro = dentro;
  if (dentro) {
    m_fecha.stop();
  } else if (!m_arrastando) {
    recolherDepois(450);
  }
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
  m_arrastando = false;
  const auto r = m_arrasto.soltar(destino, norvald::caminhosDoTexto(uriList));
  ler();
  m_aviso = r.aviso;
  redesenhar();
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
  auto raiz = ui::column({.out = &m_raiz, .align = FlexAlign::Stretch, .gap = 0.0F, .padding = kPad * 0.5F * s});
  raiz->setFill(norvald::relevo::bandeja());
  raiz->setBorder(e::aro(), 1.0F);
  raiz->setRadius(e::raioPainel * s);
  auto lista = ui::column({.out = &m_lista, .align = FlexAlign::Stretch, .gap = e::rGrupo * s, .padding = kPad * 0.5F * s,
                           .flexGrow = 1.0F});
  norvald::relevo::pedra(*lista, e::raioPainel * 0.8F * s);
  raiz->addChild(std::move(lista));

  auto area = ui::inputArea({.out = &m_area});
  area->addChild(std::move(raiz));
  setRoot(std::move(area));
  m_sujo = true;
}

void NorvaldPrateleiraPanel::onOpen(std::string_view context) {
  ler(); // o Arquivos também guarda aqui
  m_aviso.clear();
  m_sujo = true;
  m_dentro = false;
  m_escolhido.clear();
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
  m_recentes.clear();
  lerDownloads();
  m_vigia.startRepeating(std::chrono::seconds(1), [this] { lerDownloads(); });
}

void NorvaldPrateleiraPanel::onClose() {
  m_fecha.stop();
  m_vigia.stop();
  m_arrastando = false;
  m_arrasto.cancelar();
  norvald::arrastoNoPainel() = false;
  m_area = nullptr;
  m_raiz = m_lista = nullptr;
  clearReleasedRoot();
}

void NorvaldPrateleiraPanel::redesenhar() {
  m_sujo = true;
  PanelManager::instance().refreshPanel("prateleira");
}

void NorvaldPrateleiraPanel::avisar(const std::string& frase) {
  m_aviso = frase;
  ler();
  // a resposta de um PDF ou da pasta escolhida chega com a gaveta já fechada: ela volta para dizer
  auto& pm = PanelManager::instance();
  if (!pm.isOpenPanel("prateleira")) {
    pm.openPanel("prateleira", PanelOpenRequest{.context = "transito"});
    m_aviso = frase; // abrir limpa o aviso
  }
  redesenhar();
}

void NorvaldPrateleiraPanel::lerDownloads() {
  static const auto pasta = norvald::ArmazenamentoPastas::daConta();
  auto novos = norvald::itensRecentes(pasta.downloads, pasta.imagens, kRecentes);
  const std::uint64_t copias = m_svc.clipboard != nullptr ? m_svc.clipboard->changeSerial() : 0;
  if (novos != m_recentes || copias != m_copiasVistas) {
    m_recentes = std::move(novos);
    m_copiasVistas = copias;
    redesenhar();
  }
}

void NorvaldPrateleiraPanel::agir(norvald::DestinoArrasto d, const std::string& caminho) {
  const auto r = norvald::PrateleiraAcoes::fazer(
      d, {caminho}, norvald::PrateleiraAcoes::Guardar::Mover, m_svc.platform,
      [vivo = m_vivo, this](const std::string& frase) { if (*vivo) avisar(frase); }
  );
  if (r.feito && d != norvald::DestinoArrasto::Pdf) {
    PanelManager::instance().closePanelById("prateleira"); // o app ou a escolha de pasta toma a frente
    return;
  }
  m_aviso = r.aviso;
  redesenhar();
}

void NorvaldPrateleiraPanel::copiar(const std::string& caminho) {
  if (m_svc.clipboard == nullptr) return;
  (void)m_svc.clipboard->copyText(norvald::uriDoArquivo(caminho), "text/uri-list");
  m_aviso = "Copiado. Cole em qualquer app.";
  redesenhar();
}

void NorvaldPrateleiraPanel::fixar(const std::string& caminho, bool fica) {
  if (fica) {
    (void)norvald::PrateleiraLista::guardar(caminho);
  } else {
    auto itens = norvald::PrateleiraLista::ler();
    std::erase(itens, caminho);
    norvald::PrateleiraLista::gravar(itens);
  }
  ler();
  redesenhar();
}

std::unique_ptr<Button> NorvaldPrateleiraPanel::linhaDeArquivo(const std::string& caminho, const std::string& nome,
                                                               const std::string& detalhe, bool guardado,
                                                               Renderer& renderer) {
  const float s = contentScale();
  const bool escolhido = caminho == m_escolhido;
  std::error_code erro;
  auto paleta = norvald::paletas::navegacao();
  if (escolhido) paleta.normal.bg = paleta.hover.bg = norvald::relevo::poco();
  auto linha = ui::button({.contentAlign = ButtonContentAlign::Start, .customPalette = paleta,
                           .tooltip = escolhido ? std::string{} : nome, .paddingV = e::rColado * s,
                           .paddingH = e::rGrupo * s, .gap = e::e3 * s, .radius = e::raioLinha * s,
                           .onClick = [this, caminho, escolhido] {
                             if (escolhido) {
                               PanelManager::instance().closePanelById("prateleira");
                               (void)net::openFile(caminho);
                               return;
                             }
                             m_escolhido = caminho;
                             redesenhar();
                           },
                           .onRightClick = [caminho] {
                             if (auto& f = norvald::abrirNoArquivos(); f) {
                               PanelManager::instance().closePanelById("prateleira");
                               f(fs::path(caminho).parent_path().string());
                             }
                           }});
  if (escolhido) linha->setBackgroundFinish(norvald::relevo::fundo(0.7F));
  linha->addChild(ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center, .width = kFichaL * s, .height = kFichaA * s},
                          norvald::fichaComMiniatura(caminho, fs::is_directory(caminho, erro), s, 0.56F, false, renderer,
                                                     [vivo = m_vivo, this] { if (*vivo) redesenhar(); })));
  linha->addChild(ui::column({.align = FlexAlign::Stretch, .gap = 0.0F, .flexGrow = 1.0F},
                             ui::label({.text = nome, .fontSize = e::tCorpo * s, .color = e::tinta(), .maxLines = 1,
                                        .ellipsize = TextEllipsize::Middle}),
                             ui::label({.text = detalhe, .fontSize = e::tLegenda * s, .color = e::tinta3(), .maxLines = 1})));
  const auto icone = [s](const char* g, const char* dica, bool aceso, std::function<void()> f) {
    auto p = norvald::paletas::icone();
    p.normal.label = aceso ? e::cobreClaro() : e::tinta3();
    return ui::button({.glyph = g, .glyphSize = e::iTexto * s, .customPalette = p, .tooltip = dica, .padding = 0.0F,
                       .radius = 13 * s, .width = 26 * s, .height = 26 * s, .onClick = std::move(f)});
  };
  linha->addChild(icone("copy", "Copiar para colar em outro app", false, [this, caminho] { copiar(caminho); }));
  linha->addChild(icone("pin", guardado ? "Tirar de Guardados" : "Guardar aqui", guardado,
                        [this, caminho, guardado] { fixar(caminho, !guardado); }));
  return linha;
}

std::unique_ptr<Flex> NorvaldPrateleiraPanel::acoes(const std::string& caminho) {
  const float s = contentScale();
  auto grade = ui::column({.align = FlexAlign::Stretch, .gap = e::rGrupo * s, .paddingV = e::rColado * s,
                           .paddingH = e::rColado * s});
  for (std::size_t i = 0; i < norvald::kDestinos.size(); i += 2) {
    auto par = ui::row({.align = FlexAlign::Stretch, .gap = e::rGrupo * s});
    for (const auto d : {norvald::kDestinos[i], norvald::kDestinos[i + 1]}) {
      par->addChild(ui::button({.text = norvald::PrateleiraArrasto::rotulo(d), .glyph = norvald::PrateleiraArrasto::glifo(d),
                                .fontSize = e::tLegenda * s, .glyphSize = e::iTexto * s,
                                .contentAlign = ButtonContentAlign::Start, .paddingV = e::rGrupo * s, .paddingH = e::e3 * s,
                                .gap = e::rGrupo * s, .radius = e::raioLinha * s,
                                .width = (m_largura - (2.0F * kPad + 2.0F * e::rColado + e::rGrupo + 10.0F) * s) * 0.5F,
                                .onClick = [this, d, caminho] { DeferredCall::callLater([this, d, caminho] { agir(d, caminho); }); },
                                .configure = [](Button& b) { norvald::relevo::tecla(b, false, 0.7F); }}));
    }
    grade->addChild(std::move(par));
  }
  return grade;
}

// arrastando: a gaveta inteira é destino (a mesma conta de destinoEm)
void NorvaldPrateleiraPanel::mostrarDestinos() {
  using norvald::PrateleiraArrasto;
  const float s = contentScale();
  const float altura = PrateleiraArrasto::alturaDestino(m_altura, s);
  m_lista->setGap(PrateleiraArrasto::kGap * s);
  m_lista->addChild(ui::row({.align = FlexAlign::Center, .paddingH = e::rColado * s,
                             .height = (PrateleiraArrasto::kTopo - kPad - PrateleiraArrasto::kGap) * s},
                            ui::label({.text = "Solte em cima", .fontSize = e::tTitulo * s,
                                       .fontFamily = std::string(e::fonteSerifa), .color = e::tinta()})));
  for (const auto d : norvald::kDestinos) {
    const bool aceso = m_arrasto.atual() == d;
    auto alvo = ui::row({.align = FlexAlign::Center, .gap = e::e3 * s, .paddingH = e::e4 * s, .height = altura});
    norvald::relevo::poco(*alvo, e::raioCartao * s);
    if (aceso) {
      alvo->setFill(norvald::relevo::teclaHover());
      alvo->setBackgroundFinish(norvald::relevo::brilho(norvald::TomDoAviso::Comum, true, 9.0F * s));
    }
    alvo->addChild(ui::glyph({.glyph = PrateleiraArrasto::glifo(d), .glyphSize = e::iDestaque * s, .color = e::cobreClaro()}));
    alvo->addChild(ui::label({.text = PrateleiraArrasto::rotulo(d), .fontSize = e::tSubtitulo * s, .color = e::tinta()}));
    m_lista->addChild(std::move(alvo));
  }
}

void NorvaldPrateleiraPanel::refazer(Renderer& renderer) {
  m_sujo = false;
  if (m_lista == nullptr) {
    return;
  }
  const float s = contentScale();
  m_lista->clearChildren();
  if (m_arrastando) {
    mostrarDestinos();
    return;
  }
  m_lista->setGap(e::rGrupo * s);
  const auto agora = std::chrono::system_clock::now();
  const auto secao = [s](const char* nome) {
    return ui::row({.paddingV = e::rColado * s, .paddingH = e::rColado * s},
                   ui::label({.text = nome, .fontSize = e::tCorpo * s, .fontWeight = FontWeight::SemiBold, .color = e::tinta2()}));
  };
  m_lista->addChild(ui::row(
      {.align = FlexAlign::Center, .paddingH = e::rColado * s},
      ui::label({.text = "Downloads", .fontSize = e::tTitulo * s, .fontFamily = std::string(e::fonteSerifa),
                 .color = e::tinta(), .flexGrow = 1.0F}),
      ui::button({.text = "Abrir a pasta", .fontSize = e::tLegenda * s, .paddingV = e::rColado * s, .paddingH = e::e3 * s,
                  .radius = e::raioControle * s,
                  .onClick = [] {
                    DeferredCall::callLater([] {
                      PanelManager::instance().closePanelById("prateleira");
                      if (auto& f = norvald::abrirNoArquivos(); f) f(norvald::ArmazenamentoPastas::daConta().downloads);
                    });
                  },
                  .configure = [](Button& b) { norvald::relevo::tecla(b, false, 0.7F); }})
  ));

  auto rolagem = ui::scrollView({.scrollbarVisible = true, .viewportPaddingH = 0.0F, .viewportPaddingV = 0.0F, .flexGrow = 1.0F});
  Flex* fila = rolagem->content();
  fila->setAlign(FlexAlign::Stretch);
  fila->setGap(2 * s);
  // o lugar da barra fica sempre reservado: sem isso ela cobria os ícones da direita (22/12)
  rolagem->setReserveScrollbarGutter(true);
  bool mostrouAcoes = false;
  const auto por = [&](const std::string& caminho, const std::string& nome, const std::string& detalhe, bool guardado) {
    fila->addChild(linhaDeArquivo(caminho, nome, detalhe, guardado, renderer));
    if (caminho == m_escolhido && !mostrouAcoes) {
      mostrouAcoes = true; // o mesmo arquivo pode estar em duas partes
      fila->addChild(acoes(caminho));
    }
  };

  for (const auto& x : m_recentes) {
    if (x.baixando) {
      fila->addChild(ui::row({.align = FlexAlign::Center, .gap = e::e3 * s, .paddingV = e::rColado * s, .paddingH = e::rGrupo * s},
                             ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center, .width = kFichaL * s, .height = kFichaA * s},
                                     ui::glyph({.glyph = "download", .glyphSize = e::iLista * s, .color = e::cobreClaro()})),
                             ui::column({.align = FlexAlign::Stretch, .gap = 0.0F, .flexGrow = 1.0F},
                                        ui::label({.text = x.nome, .fontSize = e::tCorpo * s, .color = e::tinta(), .maxLines = 1,
                                                   .ellipsize = TextEllipsize::Middle}),
                                        ui::label({.text = "Baixando, " + norvald::tamanhoCurto(x.tamanho) + " até agora",
                                                   .fontSize = e::tLegenda * s, .color = e::cobreClaro(), .maxLines = 1}))));
      continue;
    }
    const auto quando = norvald::haQuanto(x.quando, agora);
    por(x.caminho.string(), x.nome, x.captura ? "Captura, " + quando : quando,
        std::ranges::find(m_itens, x.caminho.string()) != m_itens.end());
  }
  if (m_recentes.empty()) {
    fila->addChild(ui::label({.text = "Nada baixado ainda.", .fontSize = e::tCorpo * s, .color = e::tinta3()}));
  }

  if (!m_itens.empty()) {
    fila->addChild(secao("Guardados"));
    std::error_code erro;
    for (const auto& c : m_itens) {
      por(c, fs::path(c).filename().string(), fs::exists(c, erro) ? "Fica até você tirar" : "Não está mais neste lugar", true);
    }
  }

  auto copiados = ui::column({.align = FlexAlign::Stretch, .gap = 2 * s});
  for (const auto& c : norvald::prateleira::emTransito()) {
    const bool cortado = norvald::prateleira::ehRecortado(c);
    auto linha = linhaDeArquivo(c, fs::path(c).filename().string(), cortado ? "Recortado, cole onde quiser" : "Copiado",
                                std::ranges::find(m_itens, c) != m_itens.end(), renderer);
    if (cortado) linha->setOpacity(0.6F);
    copiados->addChild(std::move(linha));
    if (c == m_escolhido && !mostrouAcoes) {
      mostrouAcoes = true;
      copiados->addChild(acoes(c));
    }
  }
  if (m_svc.clipboard != nullptr) {
    // senha do Cofre não chega aqui: o histórico recusa o que vem com a marca de senha
    std::size_t textos = 0;
    const auto& historico = m_svc.clipboard->history();
    for (std::size_t i = 0; i < historico.size() && textos < kCopias; ++i) {
      const auto texto = umaLinha(historico[i]);
      if (texto.empty()) continue;
      ++textos;
      const bool elo = texto.starts_with("https://") || texto.starts_with("http://");
      auto linha = ui::button({.contentAlign = ButtonContentAlign::Start, .customPalette = norvald::paletas::navegacao(),
                               .tooltip = "Copiar de novo", .paddingV = e::rColado * s, .paddingH = e::rGrupo * s,
                               .gap = e::e3 * s, .radius = e::raioLinha * s,
                               .onClick = [this, id = historico[i].storageId, quando = historico[i].timestamp] {
                                 const auto& h = m_svc.clipboard->history();
                                 for (std::size_t k = 0; k < h.size(); ++k) { // a ordem muda enquanto a gaveta está aberta
                                   if (h[k].storageId != id || h[k].timestamp != quando) continue;
                                   const bool foi = m_svc.clipboard->ensureEntryLoaded(k) && m_svc.clipboard->copyEntry(h[k]);
                                   m_aviso = foi ? "Copiado. Cole em qualquer app." : "Não consegui copiar de novo.";
                                   break;
                                 }
                                 redesenhar();
                               }});
      linha->addChild(ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center, .width = kFichaL * s, .height = kFichaA * s},
                              ui::glyph({.glyph = elo ? "link" : "align-left", .glyphSize = e::iLista * s, .color = e::tinta2()})));
      linha->addChild(ui::column(
          {.align = FlexAlign::Stretch, .gap = 0.0F, .flexGrow = 1.0F},
          ui::label({.text = texto, .fontSize = e::tCorpo * s, .color = e::tinta(), .maxLines = 1}),
          ui::label({.text = norvald::haQuanto(historico[i].capturedAt, agora), .fontSize = e::tLegenda * s, .color = e::tinta3()})));
      copiados->addChild(std::move(linha));
    }
  }
  if (!copiados->children().empty()) {
    fila->addChild(secao("Copiados"));
    fila->addChild(std::move(copiados));
  }
  m_lista->addChild(std::move(rolagem));
  if (!m_aviso.empty()) {
    m_lista->addChild(ui::label({.text = m_aviso, .fontSize = e::tLegenda * s, .color = e::tinta2(), .maxLines = 2}));
  }
}

void NorvaldPrateleiraPanel::doLayout(Renderer& renderer, float width, float height) {
  if (m_raiz == nullptr) {
    return;
  }
  if (std::abs(m_largura - width) >= 1.0F || std::abs(m_altura - height) >= 1.0F) {
    m_altura = height;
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
