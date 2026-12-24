#include "shell/norvald/ilha_cartoes.h"

#include "core/deferred_call.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/musica_site.h"
#include "shell/norvald/repetir_faixa.h"
#include "shell/norvald/tocando_agora.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"
#include "ui/controls/image.h"
#include "ui/controls/label.h"
#include "ui/controls/progress_bar.h"

#include <algorithm>
#include <chrono>

namespace e = norvald::estilo;

namespace norvald::ilha {

  namespace {

    // O cartão: vidro leve, canto 14 (26 − 12), padding e4 (texto ≥16 da borda).
    std::unique_ptr<Flex> moldura(const Medida& m) {
      const float s = m.escala;
      return ui::column({.align = FlexAlign::Stretch, .gap = e::e2 * s, .padding = e::e4 * s,
                         .fill = e::cartao(), .radius = e::raioCartao * s, .border = e::fioCartao(),
                         .borderWidth = 1.0F, .width = m.largura * s, .height = m.altura * s});
    }

    // O cartão mora DENTRO da área do ponteiro: quando ela era irmã, a capa e os textos ficavam na frente e engoliam o
    // mouse, e a ilha fechava com ele parado no Tocando (22/12, ele). O hover só troca fundo e fio, sem timer.
    std::unique_ptr<InputArea> envolver(std::unique_ptr<Flex> cartao, const Medida& m, const Gancho& g,
                                        std::function<void()> aoClicar) {
      const float s = m.escala;
      Flex* ptr = cartao.get();
      const bool clicavel = static_cast<bool>(aoClicar);
      auto area = ui::inputArea(
          {.width = m.largura * s, .height = m.altura * s,
           .onEnter = [ptr, g, clicavel](const InputArea::PointerData&) {
             if (clicavel) {
               ptr->setFill(e::cartaoHover());
               ptr->setBorder(e::cobre(0.30F), 1.0F);
               PanelManager::instance().requestRedraw();
             }
             if (g.entrou) {
               g.entrou();
             }
           },
           .onLeave = [ptr, g, clicavel] {
             if (clicavel) {
               ptr->setFill(e::cartao());
               ptr->setBorder(e::fioCartao(), 1.0F);
               PanelManager::instance().requestRedraw();
             }
             if (g.saiu) {
               g.saiu();
             }
           },
           .onClick = [aoClicar](const InputArea::PointerData&) {
             if (aoClicar) {
               DeferredCall::callLater(aoClicar);
             }
           }}
      );
      area->addChild(std::move(cartao));
      return area;
    }

    // Botão redondo do Tocando: cobre no hover; ligado (repetindo) fica em cobre; sem uso, apagado e sem clique.
    std::unique_ptr<Flex> redondo(const char* glifo, const char* dica, float tamanho, bool ligado, bool vale, float s,
                                  const Gancho& g, std::function<void()> acao) {
      const float lado = tamanho * s;
      const auto fundo = ligado ? e::cobre(0.35F) : e::iconeHover();
      auto botao = ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center, .fill = fundo,
                            .radius = lado * 0.5F, .width = lado, .height = lado});
      Flex* ptr = botao.get();
      botao->addChild(ui::glyph({.glyph = glifo, .glyphSize = e::iTexto * s, .color = vale ? e::tinta() : e::tinta3()}));
      if (!vale) {
        botao->setOpacity(0.45F);
        return botao;
      }
      botao->addChild(ui::inputArea(
          {.tooltip = dica, .x = 0.0F, .y = 0.0F, .width = lado, .height = lado, .participatesInLayout = false,
           .onEnter = [ptr, g](const InputArea::PointerData&) {
             ptr->setFill(e::cobre());
             PanelManager::instance().requestRedraw();
             if (g.entrou) {
               g.entrou();
             }
           },
           .onLeave = [ptr, g, fundo] {
             ptr->setFill(fundo);
             PanelManager::instance().requestRedraw();
             if (g.saiu) {
               g.saiu();
             }
           },
           // o comando roda depois do clique: o cartão é refeito quando o player responde
           .onClick = [acao = std::move(acao)](const InputArea::PointerData&) { DeferredCall::callLater(acao); }}
      ));
      return botao;
    }

    std::unique_ptr<Label> rotulo(const char* texto, float s) {
      return ui::label({.text = texto, .fontSize = e::tLegenda * s, .color = e::tinta2(), .maxLines = 1});
    }

    // o tempo que o site conta vale mais que o do Chrome
    TempoDaFaixa tempoAgora(const MprisService& mpris, const MprisPlayerInfo& jogador) {
      const auto& musica = MusicaSite::instancia();
      if (musica.vale(jogador) && musica.estado()->duracao > 0.0) {
        const auto agora = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
        return tempoDaFaixa(static_cast<std::int64_t>(posicaoDoSite(*musica.estado(), agora) * 1e6),
                            static_cast<std::int64_t>(musica.estado()->duracao * 1e6));
      }
      return tempoDaFaixa(mpris.positionActive().value_or(0), jogador.lengthUs);
    }

  } // namespace

  std::unique_ptr<InputArea> cartaoProximo(const ProximoCompromisso& p, double fracaoDia, Medida m, const Gancho& g,
                                      std::function<void()> aoClicar) {
    const float s = m.escala;
    auto cartao = moldura(m);
    cartao->addChild(rotulo("Próximo", s));
    cartao->addChild(ui::label({.text = p.ha ? p.hora : "—", .fontSize = e::tTitulo * s,
                                .fontFamily = std::string(e::fonteSerifa), .color = e::tinta(), .maxLines = 1}));
    cartao->addChild(ui::label({.text = p.ha ? p.titulo : "Nada marcado", .fontSize = e::tSubtitulo * s,
                                .fontWeight = FontWeight::SemiBold, .color = e::tinta(), .maxLines = 1}));
    if (p.ha) {
      cartao->addChild(ui::label({.text = p.quando, .fontSize = e::tCorpo * s, .color = e::tinta2(), .maxLines = 1}));
    }
    // o fio de cobre do dia: quanto das 24 h já passou. Duas caixas que dividem a largura pelo flexGrow.
    const float feito = static_cast<float>(std::clamp(fracaoDia, 0.02, 0.98));
    cartao->addChild(ui::row({.align = FlexAlign::Stretch, .fill = e::linha(), .radius = 2 * s, .height = 4 * s},
                             ui::box({.fill = e::cobre(), .radius = 2 * s, .flexGrow = feito * 1000.0F}),
                             // o resto deixa o trilho aparecer (caixa sem cor sai preta, e era assim no escuro)
                             ui::box({.fill = e::porModo(clearColor(), clearColor()),
                                      .flexGrow = (1.0F - feito) * 1000.0F})));
    return envolver(std::move(cartao), m, g, std::move(aoClicar));
  }

  bool BarraDoTempo::andar(const MprisService& mpris) {
    const auto jogador = barra != nullptr ? mpris.activePlayer() : std::nullopt;
    if (!jogador.has_value()) {
      return false;
    }
    const auto t = tempoAgora(mpris, *jogador);
    if (!t.ha || t.passado == mostrado) {
      return false;
    }
    mostrado = t.passado;
    passado->setText(t.passado);
    barra->setProgress(t.fracao);
    return true;
  }

  // 22/12 (ele: "um controle mais completo"): capa, faixa, artista e disco; embaixo voltar, pausar, passar e repetir.
  std::unique_ptr<InputArea> cartaoTocando(MprisService* mpris, Medida m, const Gancho& g, CapaPendente& capa,
                                           BarraDoTempo& tempo) {
    const float s = m.escala;
    const auto jogador = mpris != nullptr ? mpris->activePlayer() : std::nullopt;
    const TextoTocando t = textoTocando(jogador);
    auto cartao = moldura(m);
    if (!t.ha) {
      cartao->addChild(rotulo("Tocando", s));
      cartao->addChild(ui::label({.text = t.titulo, .fontSize = e::tCorpo * s, .color = e::tinta2(), .maxLines = 1}));
      return envolver(std::move(cartao), m, g, nullptr);
    }

    // sem imagem, o quadro de cobre
    auto quadro = ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center, .fill = e::cobre(0.35F),
                           .radius = 8 * s, .width = kCapa * s, .height = kCapa * s});
    if (!capa.caminho.empty()) {
      auto img = std::make_unique<Image>();
      capa.imagem = img.get();
      img->setFrameSize(kCapa * s, kCapa * s);
      img->setFit(ImageFit::Cover);
      img->setRadius(8 * s);
      quadro->addChild(std::move(img));
    } else {
      quadro->addChild(ui::glyph({.glyph = "music", .glyphSize = e::iDestaque * s, .color = e::cobreClaro()}));
    }

    const float larguraTexto = (m.largura - 2.0F * e::e4 - kCapa - e::e3) * s;
    auto texto = ui::column({.align = FlexAlign::Start, .justify = FlexJustify::Center, .gap = 1 * s, .flexGrow = 1.0F},
                            ui::label({.text = t.titulo, .fontSize = e::tSubtitulo * s,
                                       .fontWeight = FontWeight::SemiBold, .color = e::tinta(),
                                       .maxWidth = larguraTexto, .maxLines = 1}),
                            ui::label({.text = t.detalhe, .fontSize = e::tCorpo * s, .color = e::tinta2(),
                                       .maxWidth = larguraTexto, .maxLines = 1}));
    if (!t.album.empty()) {
      texto->addChild(ui::label({.text = t.album, .fontSize = e::tLegenda * s, .color = e::tinta3(),
                                 .maxWidth = larguraTexto, .maxLines = 1}));
    }
    cartao->addChild(ui::row({.align = FlexAlign::Center, .gap = e::e3 * s, .height = kCapa * s}, std::move(quadro),
                             std::move(texto)));

    // percorrido | barra | total: só mostra (ele: "sem controle na barra, como nos apps")
    if (const auto anda = tempoAgora(*mpris, *jogador); anda.ha) {
      const float larguraTempo = (anda.total.size() > 5 ? 46.0F : 32.0F) * s; // fixa: a barra não dança com os números
      const auto hora = [&](const std::string& texto, TextAlign lado, Label** out) {
        return ui::label({.out = out, .text = texto, .fontSize = e::tLegenda * s, .color = e::tinta2(),
                          .minWidth = larguraTempo, .maxLines = 1, .textAlign = lado});
      };
      const float larguraBarra = (m.largura - 2.0F * e::e4 - 2.0F * e::e2) * s - 2.0F * larguraTempo;
      cartao->addChild(ui::row({.align = FlexAlign::Center, .gap = e::e2 * s},
                               hora(anda.passado, TextAlign::Start, &tempo.passado),
                               ui::progressBar({.out = &tempo.barra, .fill = e::cobre(), .track = e::linha(),
                                                .radius = 2 * s, .progress = anda.fracao, .width = larguraBarra,
                                                .height = 4 * s}),
                               hora(anda.total, TextAlign::End, nullptr)));
      tempo.mostrado = anda.passado;
    }

    const bool pelaCasca = RepetirFaixa::instancia().ligado(jogador->busName);
    const auto comLoop = comSite(*jogador, MusicaSite::instancia().estado());
    const Repeticao rep = repeticaoDe(comLoop, pelaCasca);
    const bool podeRepetir = proximaRepeticao(comLoop, pelaCasca).has_value();
    auto botoes = ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center, .gap = e::e3 * s, .flexGrow = 1.0F});
    botoes->addChild(redondo("media-prev", "Voltar", 30, false, jogador->canGoPrevious, s, g,
                             [mpris] { (void)mpris->previousActive(); }));
    botoes->addChild(redondo(t.tocando ? "media-pause" : "media-play", t.tocando ? "Pausar" : "Tocar", 36, false, true,
                             s, g, [mpris] { (void)mpris->playPauseActive(); }));
    botoes->addChild(redondo("media-next", "Passar", 30, false, jogador->canGoNext, s, g,
                             [mpris] { (void)mpris->nextActive(); }));
    botoes->addChild(redondo(rep == Repeticao::Faixa ? "repeat-once" : "repeat",
                             rep == Repeticao::Faixa ? "Repetindo esta faixa"
                                 : rep == Repeticao::Lista ? "Repetindo a lista toda" : "Repetir",
                             30, rep != Repeticao::Nao, podeRepetir, s, g, [mpris] {
                               RepetirFaixa::instancia().alternar(*mpris);
                               PanelManager::instance().refreshPanel("ilha");
                             }));
    cartao->addChild(std::move(botoes));
    return envolver(std::move(cartao), m, g, nullptr);
  }

  std::unique_ptr<InputArea> cartaoAvisos(const ResumoAvisos& r, const std::string& espaco, Medida m, const Gancho& g,
                                     std::function<void()> aoClicar) {
    const float s = m.escala;
    auto cartao = moldura(m);
    cartao->addChild(rotulo("Avisos", s));
    cartao->addChild(ui::row({.align = FlexAlign::Center, .gap = e::e1 * s},
                             ui::label({.text = r.numero, .fontSize = e::tTitulo * s,
                                        .fontFamily = std::string(e::fonteSerifa), .color = e::tinta()}),
                             ui::label({.text = r.legenda, .fontSize = e::tSubtitulo * s, .fontWeight = FontWeight::SemiBold,
                                        .color = e::tinta()})));
    cartao->addChild(ui::label({.text = r.ultimo, .fontSize = e::tCorpo * s, .color = e::tinta2(),
                                .maxWidth = (m.largura - 2.0F * e::e4) * s, .maxLines = 1}));
    if (!espaco.empty()) {
      // chip do espaço: pílula com o ponto de cobre
      cartao->addChild(ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = e::e1 * 0.75F * s,
                                .paddingH = e::rGrupo * s, .fill = e::quadro(), .radius = e::raioIlha},
                               ui::box({.fill = e::cobre(), .radius = 3.5F * s, .width = 7 * s, .height = 7 * s}),
                               ui::label({.text = espaco, .fontSize = e::tLegenda * s, .color = e::tinta(), .maxLines = 1})));
    }
    return envolver(std::move(cartao), m, g, std::move(aoClicar));
  }

} // namespace norvald::ilha
