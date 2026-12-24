// 21/12/2026 (UX v4, frente U4): visual do protótipo v4 (v4/fundo.css): cartão de vidro com régua 4/8/12/16, miniaturas de
// canto 10 com aro de cobre no escolhido, nome do papel em Caslon, destaque da seleção em cobre (não mais a cor do papel).
// Norvald OS (15/12/2026): Configurações › Papel de parede e estilo, como no protótipo v2 (secPapel()).
// Prévia da mesa e do bloqueio com o papel de agora; Tema (Sempre escuro / Segue o dia); Cores do tema (do papel ou
// fixas); e o Papel de parede em coleções com miniaturas. Ele, em 14/12: "perto do Chrome, mas ainda não chegamos lá,
// principalmente na parte de temas". A lógica (catálogo, hora, cor) fica em PapelDoDia; aqui só a tela.

#include "ui/controls/button.h"
#include "config/config_service.h"
#include "core/deferred_call.h"
#include "shell/dialogs/file_dialog.h"
#include "shell/norvald/central_panel.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/central_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/norvald/papel_do_dia.h"
#include "shell/panel/panel_manager.h"
#include "system/directory_scanner.h"
#include "render/core/render_styles.h"
#include "ui/builders.h"
#include "ui/controls/box.h"
#include "ui/controls/flex.h"
#include "ui/controls/image.h"
#include "render/scene/input_area.h"
#include "ui/controls/label.h"

#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <string>

namespace e = norvald::estilo;

namespace {

  // largura útil da página, medida no print (15/12): o cartão ocupa 688 px. A conta de antes (980 − 210 − 1 − 2 × 26 =
  // 716) esquecia a margem da rolagem e o cartão "Segue o dia" passava da borda.
  constexpr float kPagina = 688.0F;
  constexpr float kRaio = 14.0F;       // v4: prévia 14 (cartão 16 → dentro 10)
  constexpr float kRaioCartao = 16.0F; // v4: .fp-card
  constexpr float kRaioMini = 10.0F;   // v4: miniatura (16 − 6 de aro)
  constexpr float kPad = 24.0F;        // 22/12: régua rCartao (era 16)
  // 22/12: o aro da seleção segue a cor do tema escolhida (antes era o cobre fixo)

  // janela estreita encolhe os cartões em vez de cortá-los
  float larguraDaPagina(float util, float s) { return util > 0.0F ? std::min(kPagina * s, util) : kPagina * s; }

  Color rgbCor(std::uint32_t hex, float a = 1.0F) { return e::rgb(hex, a); }

  Color cobreCor(float a = 1.0F) { return e::corDestaque(a); } // 22/12: a seleção segue a cor do tema

  // só a borda: o fill padrão do RoundedRectStyle é preto OPACO; sem isso a moldura cobria a imagem (15/12, "página preta")
  RoundedRectStyle soBorda(Color cor, float raio, float largura) {
    return RoundedRectStyle{.fill = rgba(0.0F, 0.0F, 0.0F, 0.0F), .border = cor, .radius = Radii(raio), .borderWidth = largura};
  }

  std::unique_ptr<Box> retangulo(float x, float y, float w, float h, RoundedRectStyle estilo) {
    return ui::box({.width = w, .height = h, .configure = [=](Box& b) {
                      b.setPosition(x, y);
                      b.setStyle(estilo);
                    }});
  }

  std::string horaAgora() {
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
    localtime_r(&t, &tm);
    char b[8];
    std::strftime(b, sizeof b, "%H:%M", &tm);
    return b;
  }

  // .cartao com o título em negrito (b) do protótipo
  std::unique_ptr<Flex> cartaoComTitulo(const char* titulo, float s) {
    auto k = ui::column({.align = FlexAlign::Stretch, .gap = e::rBloco * s});
    norvald::paletas::cartaoAjustes(*k, s);
    // v4: cartão de vidro (rgba(236,227,211,.035)), canto 16, 16 de respiro, 12 entre blocos
    k->setFill(e::cartao());
    k->setRadius(kRaioCartao * s);
    k->setPadding(kPad * s);
    k->setGap(12 * s);
    k->addChild(ui::label({.text = titulo, .fontSize = e::tCorpo * s, .color = e::tinta()}));
    return k;
  }

} // namespace

void NorvaldCentralPanel::papelDepois(std::function<void()> acao) {
  // o clique reconstrói a página: roda depois do evento, nunca dentro dele
  DeferredCall::callLater([this, vivo = std::weak_ptr<bool>(m_vivo), acao = std::move(acao)] {
    const auto v = vivo.lock();
    if (!v || !*v) {
      return;
    }
    acao();
    m_paginaSuja = true;
    PanelManager::instance().refreshPanel("central");
  });
}

std::unique_ptr<Node> NorvaldCentralPanel::papelMiniatura(const std::string& caminho, float largura, float altura,
                                                          float raio, float desfoque) {
  auto img = std::make_unique<Image>();
  img->setFrameSize(largura, altura);
  img->setFit(ImageFit::Cover);
  img->setRadius(raio);
  m_imagens.push_back({.imagem = img.get(),
                       .caminho = caminho,
                       .alvo = static_cast<int>(std::max(largura, altura)),
                       .desfoque = desfoque});
  return img;
}

// .pp-previa: mesa (1,5) | bloqueio (1) | nome, crédito e as 4 horas (1)
std::unique_ptr<Flex> NorvaldCentralPanel::papelPrevia(float largura) {
  const float s = contentScale();
  const float gap = 12 * s;
  const float uni = (largura - 2 * gap) / 3.5F;
  const float h = 170 * s;
  const float wm = uni * 1.5F;
  const float wb = uni;

  const norvald::Papel* p = m_papel->escolhido();
  const std::string img = m_papel->imagemAgora();

  auto linha = ui::row({.align = FlexAlign::Stretch, .gap = gap});

  // mesa: o papel com o topo, uma janela e o dock por cima
  auto mesa = ui::node({.width = wm, .height = h});
  mesa->addChild(papelMiniatura(img, wm, h, kRaio * s));
  const RoundedRectStyle vidroMini{.fill = e::corVidro(), .radius = Radii(8 * s)};
  mesa->addChild(retangulo(wm * 0.04F, h * 0.04F, wm * 0.92F, h * 0.06F, vidroMini));
  mesa->addChild(retangulo(wm * 0.14F, h * 0.18F, wm * 0.56F, h * 0.52F,
                           RoundedRectStyle{.fill = e::corVidro(e::kAlfaVidroJanela),
                                            .border = cobreCor(0.5F), // --borda-cobre
                                            .radius = Radii(10 * s),
                                            .borderWidth = 1.0F}));
  mesa->addChild(retangulo(wm * 0.30F, h * 0.86F, wm * 0.40F, h * 0.09F, vidroMini));
  mesa->addChild(retangulo(0, 0, wm, h, soBorda(e::fioCor(0.22F, 0.28F), kRaio * s, 1.0F)));
  linha->addChild(std::move(mesa));

  // bloqueio: o mesmo papel desfocado e mais escuro, a hora fina e o campo da senha
  auto bloq = ui::node({.width = wb, .height = h});
  bloq->addChild(papelMiniatura(img, wb, h, kRaio * s, 6.0F));
  bloq->addChild(retangulo(0, 0, wb, h,
                           RoundedRectStyle{.fill = rgbCor(0x000000, 0.40F),
                                            .border = rgbCor(0xe2d2ba, 0.22F),
                                            .radius = Radii(kRaio * s),
                                            .borderWidth = 1.0F}));
  auto centro = ui::column({.align = FlexAlign::Center, .justify = FlexJustify::Center, .gap = e::rGrupo * s, .width = wb,
                            .height = h},
                           ui::label({.text = horaAgora(), .fontSize = e::tDisplay * s, .fontWeight = FontWeight::Light,
                                      .color = fixedColorSpec(rgbCor(0xffffff))}),
                           ui::box({.width = wb * 0.5F, .height = 9 * s, .configure = [s](Box& b) {
                                      b.setStyle(RoundedRectStyle{.fill = rgbCor(0xffffff, 0.25F),
                                                                  .radius = Radii(5 * s)});
                                    }}));
  bloq->addChild(std::move(centro));
  linha->addChild(std::move(bloq));

  // .pp-info
  auto info = ui::column({.align = FlexAlign::Start, .justify = FlexJustify::Center, .gap = e::rColado * s, .paddingH = e::rColado * s,
                          .flexGrow = 1.0F});
  std::string nome = p != nullptr ? p->nome : std::string("Imagem sua");
  std::string sub = p == nullptr || !p->muda ? std::string("fixo")
                    : m_papel->segueODia()   ? std::string("muda com a hora do dia")
                                             : std::string("fica na versão da noite");
  // v4: o nome do papel em Caslon (.fp-info b)
  info->addChild(ui::label({.text = nome, .fontSize = e::tTitulo * s, .fontFamily = e::fonteSerifa, .color = e::tinta(),
                            .maxLines = 1}));
  info->addChild(ui::label({.text = sub, .fontSize = e::tLegenda * s, .color = e::tinta3()}));
  // 18/12 (R8): o crédito fica. As fotos são CC BY / CC BY-SA do Wikimedia, que exigem atribuição; as sedas são
  // nossas ("nossa") e não mostram crédito.
  if (p != nullptr && !p->autor.empty() && p->licenca != "nossa") {
    info->addChild(ui::label({.text = "foto: " + p->autor + " · " + p->licenca, .fontSize = e::tLegenda * s,
                              .color = e::tinta3(), .maxWidth = uni, .maxLines = 2}));
  }
  linha->addChild(std::move(info));
  return linha;
}

// Tema: dois cartões com a amostra de 44 à esquerda
std::unique_ptr<Flex> NorvaldCentralPanel::papelTema() {
  const float s = contentScale();
  auto k = cartaoComTitulo("Papel ao longo do dia", s);
  auto fila = ui::row({.align = FlexAlign::Stretch, .gap = e::rBloco * s});
  const bool segue = m_papel->segueODia();
  const float w = (larguraDaPagina(m_larguraPagina, s) - 2 * kPad * s - 12 * s) / 2.0F;

  struct Opcao {
    const char* nome;
    const char* sub;
    bool sel;
    bool segue;
  };
  const Opcao opcoes[] = {{"Papel da noite", "o papel não muda", !segue, false},
                          {"Segue o dia", "nascer e pôr do sol daqui", segue, true}};
  for (const auto& o : opcoes) {
    auto amostra = ui::box({.width = 44 * s, .height = 44 * s, .configure = [s, o](Box& b) {
                              RoundedRectStyle st{.fillMode = FillMode::LinearGradient,
                                                  .gradientDirection = GradientDirection::Horizontal,
                                                  .radius = Radii(10 * s)};
                              if (o.segue) {
                                // céu de dia e de noite, meio a meio
                                st.gradientStops = {{{.position = 0.0F, .color = rgbCor(0x9cc3e6)},
                                                     {.position = 0.5F, .color = rgbCor(0x9cc3e6)},
                                                     {.position = 0.5F, .color = rgbCor(0x16203a)},
                                                     {.position = 1.0F, .color = rgbCor(0x16203a)}}};
                              } else {
                                st.gradientStops = {{{.position = 0.0F, .color = rgbCor(0x3a5244)},
                                                     {.position = 0.33F, .color = rgbCor(0x2c4135)},
                                                     {.position = 0.66F, .color = rgbCor(0x213127)},
                                                     {.position = 1.0F, .color = rgbCor(0x16231d)}}};
                              }
                              b.setStyle(st);
                            }});
    auto texto = ui::column({.align = FlexAlign::Start, .gap = 2 * s, .flexGrow = 1.0F},
                            ui::label({.text = o.nome, .fontSize = e::tCorpo * s, .color = e::tinta()}),
                            ui::label({.text = o.sub, .fontSize = e::tLegenda * s, .color = e::tinta3()}));
    auto corpo = ui::row({.align = FlexAlign::Center, .gap = e::rBloco * s, .padding = e::rBloco * s,
                          .fill = o.sel ? e::cobre(0.10F) : e::transparente(), .radius = 12 * s,
                          .border = o.sel ? e::cobre() : e::linha(), .borderWidth = 1.0F, .width = w},
                         std::move(amostra), std::move(texto));
    const bool vaiSeguir = o.segue;
    fila->addChild(ui::inputArea(
        {.width = w, .height = 68 * s,
         .onClick = [this, vaiSeguir](const InputArea::PointerData&) {
           papelDepois([this, vaiSeguir] {
             m_papel->seguirODia(vaiSeguir);
           });
         }},
        std::move(corpo)
    ));
  }
  k->addChild(std::move(fila));
  return k;
}

// Interface: escura (padrão), clara ou pelo sol (theme.mode; os apps acompanham pelo color-scheme)
std::unique_ptr<Flex> NorvaldCentralPanel::papelInterface() {
  const float s = contentScale();
  auto k = cartaoComTitulo("Interface", s);
  auto fila = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s});
  struct Modo {
    const char* nome;
    ThemeMode modo;
  };
  constexpr Modo kModos[] = {{"Escura", ThemeMode::Dark}, {"Clara", ThemeMode::Light}, {"Segue o sol", ThemeMode::Auto}};
  const ThemeMode atual = m_svc.config->config().theme.mode;
  for (const auto& m : kModos) {
    const ThemeMode modo = m.modo;
    fila->addChild(ui::button({.text = m.nome, .fontSize = e::tLegenda * s,
                               .customPalette = norvald::central::botao(atual == modo), .paddingV = e::rGrupo * s,
                               .paddingH = e::rGrupo * s, .radius = norvald::central::kRaioLinha * s,
                               .onClick = [this, modo] {
                                 papelDepois([this, modo] { m_svc.config->setThemeMode(modo); });
                               }}));
  }
  k->addChild(std::move(fila));
  k->addChild(ui::label({.text = "Segue o sol: clara de dia, escura à noite. O bloqueio fica sempre escuro.",
                         .fontSize = e::tLegenda * s, .color = e::tinta3()}));
  return k;
}

// Cores do tema: "Do papel" (as 4 variações, meio a meio) e "Fixas"
std::unique_ptr<Flex> NorvaldCentralPanel::papelCores() {
  const float s = contentScale();
  auto k = cartaoComTitulo("Cores do tema", s);
  auto fila = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s});
  const float lado = 38 * s;

  // a dica é std::string: um const char* nulo aqui derrubava a casca (15/12, ao abrir a página)
  const auto bolinha = [&](std::uint32_t c1, std::uint32_t c2, bool sel, std::function<void()> acao,
                           const std::string& dica) {
    auto n = ui::node({.width = lado, .height = lado});
    n->addChild(retangulo(0, 0, lado, lado,
                          RoundedRectStyle{.fill = e::fioCor(0.06F, 0.08F),
                                           .border = sel ? cobreCor() : rgbCor(0x000000, 0.0F),
                                           .radius = Radii(lado / 2),
                                           .borderWidth = 2.0F}));
    const float d = lado - 10 * s;
    RoundedRectStyle cor{.fillMode = FillMode::LinearGradient, .gradientDirection = GradientDirection::Horizontal,
                         .radius = Radii(d / 2)};
    cor.gradientStops = {{{.position = 0.0F, .color = rgbCor(c1)},
                          {.position = 0.5F, .color = rgbCor(c1)},
                          {.position = 0.5F, .color = rgbCor(c2)},
                          {.position = 1.0F, .color = rgbCor(c2)}}};
    n->addChild(retangulo(5 * s, 5 * s, d, d, cor));
    std::optional<std::string> dicaOpcional;
    if (!dica.empty()) {
      dicaOpcional = dica;
    }
    fila->addChild(ui::inputArea({.tooltip = dicaOpcional, .width = lado, .height = lado,
                                  .onClick = [this, acao = std::move(acao)](const InputArea::PointerData&) {
                                    papelDepois(acao);
                                  }},
                                 std::move(n)));
  };

  fila->addChild(ui::label({.text = "Do papel", .fontSize = e::tLegenda * s, .color = e::tinta3()}));
  const std::uint32_t base = m_papel->corDoPapel();
  if (base == 0) {
    fila->addChild(ui::label({.text = "medindo a cor…", .fontSize = e::tLegenda * s, .color = e::tinta3()}));
  } else {
    static constexpr const char* nomes[] = {"Tom", "Neutra", "Viva", "Expressiva"};
    const auto vs = norvald::variacoesDaCor(base);
    for (int i = 0; i < 4; ++i) {
      bolinha(vs[static_cast<std::size_t>(i)].first, vs[static_cast<std::size_t>(i)].second,
              m_papel->variacao() == i, [this, i] { m_papel->usarVariacao(i); }, nomes[i]);
    }
  }
  fila->addChild(ui::row({.width = 14 * s}));
  fila->addChild(ui::label({.text = "Fixas", .fontSize = e::tLegenda * s, .color = e::tinta3()}));
  for (const std::uint32_t c : norvald::coresFixas()) {
    bolinha(c, c, m_papel->variacao() < 0 && m_papel->corFixa() == c, [this, c] { m_papel->usarCorFixa(c); },
            norvald::hexDe(c));
  }
  k->addChild(std::move(fila));
  return k;
}

// Papel de parede: as coleções em mosaico (uma grande, duas pequenas) ou, aberta, a grade de 4 por linha
std::unique_ptr<Flex> NorvaldCentralPanel::papelColecoes(float largura) {
  const float s = contentScale();
  auto k = cartaoComTitulo("Papel de parede", s);
  const float util = largura - 2 * kPad * s;
  const auto& todos = m_papel->catalogo();
  const norvald::Periodo per = m_papel->segueODia() ? m_papel->periodoAgora() : norvald::Periodo::Noite;
  const auto capa = [per](const norvald::Papel& p) {
    return !p.mini.empty() ? p.mini : p.horas[static_cast<std::size_t>(per)];
  };

  // 20/12/2026: "Minhas imagens". PapelDoDia::escolherImagem existia sem botão (conferência C, §20.4). O papel escolhido
  // vira fixo (não muda com a hora) e a cor do tema sai da imagem.
  const auto minhasImagens = [this, s]() {
    auto l = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = e::rColado * s});
    l->addChild(ui::column({.align = FlexAlign::Start, .gap = 2 * s, .flexGrow = 1.0F},
                           ui::label({.text = "Minhas imagens", .fontSize = e::tCorpo * s, .color = e::tinta()}),
                           ui::label({.text = "Usa uma foto sua como papel; ela fica fixa, sem mudar com a hora",
                                      .fontSize = e::tLegenda * s, .color = e::tinta3()})));
    l->addChild(ui::button(
        {.text = "Escolher imagem…", .fontSize = e::tLegenda * s, .customPalette = norvald::paletas::botao(false),
         .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s, .radius = 9 * s, .onClick = [papel = m_papel] {
           FileDialogOptions opcoes;
           opcoes.mode = FileDialogMode::Open;
           opcoes.title = "Escolher a imagem do papel de parede";
           opcoes.extensions = DirectoryScanner::imageExtensionFilter(true);
           if (const char* h = std::getenv("HOME"); h != nullptr) {
             std::error_code ec;
             const std::filesystem::path imagens = std::filesystem::path(h) / "Imagens";
             opcoes.startDirectory = std::filesystem::is_directory(imagens, ec) ? imagens : std::filesystem::path(h);
           }
           (void)FileDialog::open(std::move(opcoes), [papel](std::optional<std::filesystem::path> escolhida) {
             if (escolhida.has_value() && papel != nullptr) {
               papel->escolherImagem(escolhida->string());
             }
           });
         }}));
    return l;
  };

  if (m_colAberta.empty()) {
    const float gap = 12 * s;
    const float w = (util - 2 * gap) / 3.0F;
    const float h = w * 0.75F;
    auto fila = ui::row({.align = FlexAlign::Start, .gap = gap});
    for (const auto& col : norvald::colecoes()) {
      std::vector<const norvald::Papel*> itens;
      for (const auto& p : todos) {
        if (p.colecao == col.id) {
          itens.push_back(&p);
        }
      }
      if (itens.empty()) {
        continue;
      }
      const auto item = [&](std::size_t i) { return itens[std::min(i, itens.size() - 1)]; };
      auto n = ui::node({.width = w, .height = h});
      const float g = 3 * s;
      const float wg = (w - g) * 2.0F / 3.0F;
      const float wp = w - g - wg;
      const float hp = (h - g) / 2.0F;
      auto a = papelMiniatura(capa(*item(0)), wg, h, 0.0F);
      auto b = papelMiniatura(capa(*item(1)), wp, hp, 0.0F);
      b->setPosition(wg + g, 0);
      auto c = papelMiniatura(capa(*item(2)), wp, hp, 0.0F);
      c->setPosition(wg + g, hp + g);
      n->addChild(std::move(a));
      n->addChild(std::move(b));
      n->addChild(std::move(c));
      // faixa escura embaixo com o nome
      RoundedRectStyle sombra{.fillMode = FillMode::LinearGradient, .gradientDirection = GradientDirection::Vertical};
      sombra.gradientStops = {{{.position = 0.0F, .color = rgbCor(0x000000, 0.0F)},
                               {.position = 0.4F, .color = rgbCor(0x000000, 0.35F)},
                               {.position = 0.8F, .color = rgbCor(0x000000, 0.62F)},
                               {.position = 1.0F, .color = rgbCor(0x000000, 0.72F)}}};
      n->addChild(retangulo(0, h - 56 * s, w, 56 * s, sombra));
      auto rotulo = ui::column({.align = FlexAlign::Start, .gap = 1 * s},
                               ui::label({.text = col.nome, .fontSize = e::tCorpo * s, .fontWeight = FontWeight::Normal,
                                          .color = fixedColorSpec(rgbCor(0xffffff))}),
                               ui::label({.text = std::to_string(itens.size()) + " papéis · " + col.sub,
                                          .fontSize = e::tLegenda * s, .color = fixedColorSpec(rgbCor(0xffffff, 0.75F))}));
      rotulo->setPosition(10 * s, h - 44 * s);
      n->addChild(std::move(rotulo));
      // cantos arredondados por cima do mosaico (a moldura recorta o desenho)
      n->setClipChildren(true);
      const std::string id = col.id;
      fila->addChild(ui::inputArea(
          {.width = w, .height = h, .clipChildren = true,
           .onClick = [this, id](const InputArea::PointerData&) { papelDepois([this, id] { m_colAberta = id; }); },
          },
          std::move(n)
      ));
    }
    k->addChild(std::move(fila));
    k->addChild(minhasImagens());
    return k;
  }

  // coleção aberta
  const norvald::Colecao* aberta = nullptr;
  for (const auto& col : norvald::colecoes()) {
    if (m_colAberta == col.id) {
      aberta = &col;
    }
  }
  k->addChild(ui::button({.text = "‹ Coleções", .fontSize = e::tCorpo * s, .customPalette = norvald::paletas::icone(),
                          .paddingV = 2 * s, .paddingH = 0.0F,
                          .onClick = [this] { papelDepois([this] { m_colAberta.clear(); }); }}));
  if (aberta != nullptr) {
    k->addChild(ui::row({.align = FlexAlign::End, .gap = e::rGrupo * s},
                        ui::label({.text = aberta->nome, .fontSize = e::tCorpo * s, .fontWeight = FontWeight::Normal,
                                   .color = e::tinta()}),
                        ui::label({.text = aberta->sub, .fontSize = e::tLegenda * s, .color = e::tinta3()})));
  }
  const float gap = 12 * s;
  const float w = (util - 3 * gap) / 4.0F;
  const float h = w * 10.0F / 16.0F;
  const norvald::Papel* atual = m_papel->escolhido();
  auto grade = ui::column({.align = FlexAlign::Start, .gap = gap});
  std::unique_ptr<Flex> fila;
  int naFila = 0;
  for (const auto& p : todos) {
    if (p.colecao != m_colAberta) {
      continue;
    }
    if (!fila || naFila == 4) {
      if (fila) {
        grade->addChild(std::move(fila));
      }
      fila = ui::row({.align = FlexAlign::Start, .gap = gap});
      naFila = 0;
    }
    auto n = ui::node({.width = w, .height = h});
    n->addChild(papelMiniatura(capa(p), w, h, kRaioMini * s));
    RoundedRectStyle sombra{.fillMode = FillMode::LinearGradient, .gradientDirection = GradientDirection::Vertical,
                            .radius = Radii(0, 0, kRaioMini * s, kRaioMini * s)};
    sombra.gradientStops = {{{.position = 0.0F, .color = rgbCor(0x000000, 0.0F)},
                             {.position = 0.5F, .color = rgbCor(0x000000, 0.25F)},
                             {.position = 0.8F, .color = rgbCor(0x000000, 0.45F)},
                             {.position = 1.0F, .color = rgbCor(0x000000, 0.55F)}}};
    n->addChild(retangulo(0, h - 26 * s, w, 26 * s, sombra));
    auto nome = ui::label({.text = p.nome, .fontSize = e::tLegenda * s, .color = fixedColorSpec(rgbCor(0xffffff)),
                           .maxWidth = w - 12 * s, .maxLines = 1});
    nome->setPosition(6 * s, h - 19 * s);
    n->addChild(std::move(nome));
    if (atual == &p) {
      // v4: outline 2 px + offset 2 em cobre (a moldura sai 4 px para fora da miniatura)
      n->addChild(retangulo(-4 * s, -4 * s, w + 8 * s, h + 8 * s, soBorda(cobreCor(), (kRaioMini + 4) * s, 2.0F)));
    }
    const std::string id = p.id;
    fila->addChild(ui::inputArea({.tooltip = p.autor.empty() || p.licenca == "nossa"
                                                 ? p.nome
                                                 : p.nome + " · foto: " + p.autor + " · " + p.licenca,
                                  .width = w, .height = h,
                                  .onClick = [this, id](const InputArea::PointerData&) {
                                    papelDepois([this, id] {
                                      m_papel->escolher(id);
                                    });
                                  }},
                                 std::move(n)));
    ++naFila;
  }
  if (fila) {
    grade->addChild(std::move(fila));
  }
  k->addChild(std::move(grade));
  k->addChild(minhasImagens());
  return k;
}

void NorvaldCentralPanel::paginaPapel(Flex& c) {
  const float s = contentScale();
  c.addChild(titulo("Papel de parede e estilo", "Do claro ao escuro; as cores da interface podem vir do papel."));
  if (m_papel == nullptr) {
    auto k = cartao();
    k->addChild(linha("Papel de parede indisponível", "O catálogo não carregou. Reabra a Central em instantes."));
    c.addChild(std::move(k));
    return;
  }
  c.addChild(papelPrevia(larguraDaPagina(m_larguraPagina, s)));
  c.addChild(papelInterface());
  c.addChild(papelTema());
  c.addChild(papelCores());
  c.addChild(papelColecoes(larguraDaPagina(m_larguraPagina, s)));
}
