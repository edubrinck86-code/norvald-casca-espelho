#include "shell/norvald/ilha_cartoes.h"

#include "core/deferred_call.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/tocando_agora.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"
#include "ui/controls/image.h"

#include <algorithm>

namespace e = norvald::estilo;

namespace norvald::ilha {

  namespace {

    // O cartão: vidro leve, canto 14 (26 − 12), padding e4 (texto ≥16 da borda), e a área transparente por cima.
    // O hover só troca fundo e fio (≤90 ms no protótipo; aqui é troca direta, sem animação, para não ter timer).
    std::unique_ptr<Flex> moldura(const Medida& m, const Gancho& g, std::function<void()> aoClicar) {
      const float s = m.escala;
      auto cartao = ui::column({.align = FlexAlign::Stretch, .gap = e::e2 * s, .padding = e::e4 * s,
                                .fill = e::cartao(), .radius = e::raioCartao * s, .border = e::fioCartao(),
                                .borderWidth = 1.0F, .width = m.largura * s, .height = m.altura * s});
      Flex* ptr = cartao.get();
      const bool clicavel = static_cast<bool>(aoClicar);
      cartao->addChild(ui::inputArea(
          {.x = 0.0F, .y = 0.0F, .width = m.largura * s, .height = m.altura * s, .participatesInLayout = false,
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
      ));
      return cartao;
    }

    std::unique_ptr<Label> rotulo(const char* texto, float s) {
      return ui::label({.text = texto, .fontSize = e::tLegenda * s, .color = e::tinta2(), .maxLines = 1});
    }

  } // namespace

  std::string caminhoDaCapa(const std::string& artUrl) {
    constexpr std::string_view kFile = "file://";
    if (artUrl.starts_with(kFile)) {
      return artUrl.substr(kFile.size());
    }
    return {};
  }

  std::unique_ptr<Flex> cartaoProximo(const ProximoCompromisso& p, double fracaoDia, Medida m, const Gancho& g,
                                      std::function<void()> aoClicar) {
    const float s = m.escala;
    auto cartao = moldura(m, g, std::move(aoClicar));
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
                             // o resto do trilho: a caixa sem cor sai preta; no claro deixa o trilho aparecer (escuro igual)
                             ui::box({.fill = e::porModo(e::rgb(0x000000), clearColor()),
                                      .flexGrow = (1.0F - feito) * 1000.0F})));
    return cartao;
  }

  std::unique_ptr<Flex> cartaoTocando(MprisService* mpris, Medida m, const Gancho& g, CapaPendente& capa) {
    const float s = m.escala;
    const auto jogador = mpris != nullptr ? mpris->activePlayer() : std::nullopt;
    const TextoTocando t = textoTocando(jogador);
    auto cartao = moldura(m, g, nullptr);
    cartao->addChild(rotulo("Tocando", s));
    capa = {};
    if (!t.ha) {
      cartao->addChild(ui::label({.text = t.titulo, .fontSize = e::tCorpo * s, .color = e::tinta2(), .maxLines = 1}));
      return cartao;
    }

    // capa 40×40, canto 8; sem imagem, o quadro de cobre
    auto quadro = ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center, .fill = e::cobre(0.35F),
                           .radius = 8 * s, .width = 40 * s, .height = 40 * s});
    capa.caminho = caminhoDaCapa(jogador->artUrl);
    if (!capa.caminho.empty()) {
      auto img = std::make_unique<Image>();
      capa.imagem = img.get();
      img->setFrameSize(40 * s, 40 * s);
      img->setFit(ImageFit::Cover);
      quadro->addChild(std::move(img));
    } else {
      quadro->addChild(ui::glyph({.glyph = "music", .glyphSize = e::iDestaque * s, .color = e::cobreClaro()}));
    }

    // pausar: círculo de 30, cobre no hover; o comando roda depois do clique (o cartão é refeito quando o player responde)
    auto botao = ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center, .fill = e::iconeHover(),
                          .radius = 15 * s, .width = 30 * s, .height = 30 * s});
    Flex* botaoPtr = botao.get();
    botao->addChild(ui::glyph({.glyph = t.tocando ? "media-pause" : "media-play", .glyphSize = e::iTexto * s,
                               .color = e::tinta()}));
    botao->addChild(ui::inputArea(
        {.x = 0.0F, .y = 0.0F, .width = 30 * s, .height = 30 * s, .participatesInLayout = false,
         .onEnter = [botaoPtr, g](const InputArea::PointerData&) {
           botaoPtr->setFill(e::cobre());
           PanelManager::instance().requestRedraw();
           if (g.entrou) {
             g.entrou();
           }
         },
         .onLeave = [botaoPtr, g] {
           botaoPtr->setFill(e::iconeHover());
           PanelManager::instance().requestRedraw();
           if (g.saiu) {
             g.saiu();
           }
         },
         .onClick = [mpris](const InputArea::PointerData&) {
           DeferredCall::callLater([mpris] {
             if (mpris != nullptr) {
               mpris->playPauseActive();
             }
           });
         }}
    ));

    const float textoLargura = m.largura - 2.0F * e::e4 - 40.0F - 30.0F - 2.0F * e::e3;
    cartao->addChild(ui::row(
        {.align = FlexAlign::Center, .gap = e::e3 * s, .flexGrow = 1.0F}, std::move(quadro),
        ui::column({.align = FlexAlign::Start, .justify = FlexJustify::Center, .gap = 2 * s, .flexGrow = 1.0F},
                   ui::label({.text = t.titulo, .fontSize = e::tSubtitulo * s, .fontWeight = FontWeight::SemiBold,
                              .color = e::tinta(), .maxWidth = textoLargura * s, .maxLines = 1}),
                   ui::label({.text = t.detalhe, .fontSize = e::tCorpo * s, .color = e::tinta2(),
                              .maxWidth = textoLargura * s, .maxLines = 1})),
        std::move(botao)));
    return cartao;
  }

  std::unique_ptr<Flex> cartaoAvisos(const ResumoAvisos& r, const std::string& espaco, Medida m, const Gancho& g,
                                     std::function<void()> aoClicar) {
    const float s = m.escala;
    auto cartao = moldura(m, g, std::move(aoClicar));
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
    return cartao;
  }

} // namespace norvald::ilha
