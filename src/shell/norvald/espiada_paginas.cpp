#include "shell/norvald/espiada_paginas.h"

#include "core/deferred_call.h"
#include "dbus/mpris/mpris_art.h"
#include "render/scene/input_area.h"
#include "ui/builders.h"
#include "ui/controls/image.h"
#include "ui/controls/label.h"
#include "ui/controls/progress_bar.h"
#include "ui/controls/ring.h"
#include "ui/norvald_estilo.h"
#include "ui/norvald_relevo.h"

#include <algorithm>

namespace e = norvald::estilo;
namespace r = norvald::relevo;

namespace norvald::espiada {

  namespace {
    constexpr float kVao = 18.0F;
    constexpr float kAnel = 78.0F;
    constexpr float kSelo = 46.0F;

    ColorSpec cor(Tom t) {
      switch (t) {
      case Tom::Urgente: return colorSpecFromRole(ColorRole::Error);
      case Tom::Zap: return fixedColorSpec(rgba(0.145F, 0.647F, 0.341F, 1.0F));
      case Tom::Comum: break;
      }
      return colorSpecFromRole(ColorRole::Primary);
    }

    // a página ocupa a largura do assunto; o texto de dentro nunca muda de tamanho com a mola
    std::unique_ptr<InputArea>
    envolver(std::unique_ptr<Flex> miolo, Tamanho t, float s, std::function<void()> aoClicar) {
      const float altura = t.altura - kTopo;
      miolo->setSize((t.largura - 2.0F * kMargem) * s, altura * s);
      miolo->setPosition(kMargem * s, 0.0F);
      auto area = ui::inputArea({
          .width = t.largura * s,
          .height = altura * s,
          .participatesInLayout = false,
          .onClick = [aoClicar](const InputArea::PointerData&) { DeferredCall::callLater(aoClicar); },
      });
      area->addChild(std::move(miolo));
      return area;
    }

    std::unique_ptr<Label> titulo(const std::string& texto, float largura, float s, int linhas = 1) {
      return ui::label({
          .text = texto,
          .fontSize = 19.0F * s,
          .fontWeight = FontWeight::Normal,
          .fontFamily = std::string(e::kLetraTitulo),
          .color = e::tinta(),
          .maxWidth = largura * s,
          .maxLines = linhas,
          .ellipsize = TextEllipsize::End,
      });
    }

    std::unique_ptr<Label> detalhe(const std::string& texto, float largura, float s, float corpo = 13.5F) {
      return ui::label({
          .text = texto,
          .fontSize = corpo * s,
          .color = e::tintaCalma(),
          .maxWidth = largura * s,
          .maxLines = 1,
          .ellipsize = TextEllipsize::End,
      });
    }

    std::unique_ptr<Flex> selo(const char* glifo, Tom t, float s) {
      auto peca = ui::row(
          {.align = FlexAlign::Center,
           .justify = FlexJustify::Center,
           .minWidth = kSelo * s,
           .minHeight = kSelo * s,
           .width = kSelo * s,
           .height = kSelo * s},
          ui::glyph({.glyph = glifo, .glyphSize = 21.0F * s, .color = cor(t)})
      );
      r::poco(*peca, kSelo * 0.5F * s, 0.8F);
      return peca;
    }

    std::unique_ptr<Button> redondo(
        const char* glifo, std::string dica, float lado, bool principal, bool ligado, bool vale, float s,
        const std::function<void()>& apertou, std::function<void()> acao
    ) {
      return ui::button({
          .glyph = glifo,
          .glyphSize = (principal ? 20.0F : 17.0F) * s,
          .enabled = vale,
          .selected = ligado,
          .variant = principal ? ButtonVariant::Primary : ButtonVariant::Default,
          .tooltip = std::move(dica),
          .minWidth = lado * s,
          .minHeight = lado * s,
          .padding = 0.0F,
          .radius = lado * 0.5F * s,
          // o comando roda depois do clique: a página é refeita quando o player responde
          .onClick =
              [acao = std::move(acao), apertou] {
                apertou();
                DeferredCall::callLater(acao);
              },
      });
    }

  } // namespace

  bool Barra::andar(const MprisService& mpris) {
    const auto jogador = barra != nullptr ? mpris.activePlayer() : std::nullopt;
    if (!jogador.has_value()) {
      return false;
    }
    const auto t = tempo(mpris.positionActive().value_or(0), jogador->lengthUs);
    if (!t.ha || t.passado == mostrado) {
      return false;
    }
    mostrado = t.passado;
    passado->setText(t.passado);
    barra->setProgress(t.fracao);
    return true;
  }

  std::unique_ptr<InputArea> paginaAviso(
      const Notification& n, const Acoes& acoes, float s, std::function<void()> aoClicar,
      std::function<void(const std::string&)> aoAgir
  ) {
    const Tamanho t = tamanho(Assunto::Aviso, !acoes.empty());
    const float larg = t.largura - 2.0F * kMargem - kSelo - kVao;
    std::string corpo = n.body;
    std::ranges::replace(corpo, '\n', ' ');
    const bool temTitulo = !n.summary.empty();
    auto texto = ui::column({.align = FlexAlign::Start, .gap = 2.0F * s, .flexGrow = 1.0F});
    texto->addChild(titulo(temTitulo ? n.summary : corpo, larg, s, temTitulo && !corpo.empty() ? 1 : 2));
    if (temTitulo && !corpo.empty()) {
      texto->addChild(detalhe(corpo, larg, s));
    }
    texto->addChild(detalhe(n.appName, larg, s, 12.0F));
    auto miolo = ui::column(
        {.align = FlexAlign::Stretch, .gap = 12.0F * s},
        ui::row({.align = FlexAlign::Center, .gap = kVao * s}, selo("bell", tom(n), s), std::move(texto))
    );
    if (!acoes.empty()) {
      auto linha = ui::row({.align = FlexAlign::Center, .gap = 10.0F * s});
      linha->addChild(ui::row({.minWidth = (kSelo + kVao - 10.0F) * s}));
      bool principal = true;
      for (const auto& [chave, rotulo] : acoes) {
        linha->addChild(ui::button({
            .text = rotulo,
            .fontSize = 13.0F * s,
            .variant = principal ? ButtonVariant::Primary : ButtonVariant::Default,
            .minHeight = 32.0F * s,
            .paddingV = 0.0F,
            .paddingH = 16.0F * s,
            .radius = 16.0F * s,
            .onClick = [aoAgir, chave] { DeferredCall::callLater([aoAgir, chave] { aoAgir(chave); }); },
        }));
        principal = false;
      }
      miolo->addChild(std::move(linha));
    }
    return envolver(std::move(miolo), t, s, std::move(aoClicar));
  }

  std::unique_ptr<InputArea> paginaTocando(
      MprisService& mpris, float s, Capa& capa, Barra& barra, std::function<void()> aoClicar, std::function<void()> apertou
  ) {
    const Tamanho t = tamanho(Assunto::Tocando);
    const auto jogador = mpris.activePlayer();
    constexpr float kTeclas = 36.0F * 3.0F + 46.0F + 3.0F * 9.0F;
    const float larg = t.largura - 2.0F * kMargem - kCapa - kTeclas - 2.0F * kVao;

    auto quadro = ui::row({
        .align = FlexAlign::Center,
        .justify = FlexJustify::Center,
        .minWidth = kCapa * s,
        .minHeight = kCapa * s,
        .width = kCapa * s,
        .height = kCapa * s,
    });
    r::tecla(*quadro, 18.0F * s);
    if (!capa.caminho.empty()) {
      quadro->addChild(ui::image(
          {.out = &capa.imagem, .fit = ImageFit::Cover, .radius = 18.0F * s, .width = kCapa * s, .height = kCapa * s}
      ));
    } else {
      quadro->addChild(ui::glyph(
          {.glyph = "disc", .glyphSize = 34.0F * s, .color = colorSpecFromRole(ColorRole::Primary)}
      ));
    }

    auto texto = ui::column(
        {.align = FlexAlign::Stretch, .justify = FlexJustify::Center, .gap = 2.0F * s, .width = larg * s}
    );
    std::string artista = jogador.has_value() ? mpris::joinArtists(jogador->artists) : std::string{};
    if (artista.empty() && jogador.has_value()) {
      artista = jogador->identity;
    }
    const bool semNome = !jogador.has_value() || (jogador->title.empty() && jogador->identity.empty());
    texto->addChild(titulo(semNome ? "Nada tocando" : jogador->title.empty() ? jogador->identity : jogador->title, larg, s));
    texto->addChild(detalhe(artista, larg, s));
    if (!jogador.has_value()) {
      auto linha = ui::row({.align = FlexAlign::Center, .gap = kVao * s}, std::move(quadro), std::move(texto));
      return envolver(std::move(linha), t, s, std::move(aoClicar));
    }
    if (const auto anda = tempo(mpris.positionActive().value_or(0), jogador->lengthUs); anda.ha) {
      texto->addChild(ui::row({.minHeight = 6.0F * s}));
      texto->addChild(ui::progressBar({
          .out = &barra.barra,
          .fill = colorSpecFromRole(ColorRole::Primary),
          .track = r::poco(),
          .radius = 3.0F * s,
          .progress = anda.fracao,
          .width = larg * s,
          .height = 6.0F * s,
      }));
      texto->addChild(ui::row(
          {.align = FlexAlign::Center},
          ui::label({
              .out = &barra.passado,
              .text = anda.passado,
              .fontSize = 12.0F * s,
              .color = e::tintaCalma(),
              .maxLines = 1,
              .flexGrow = 1.0F,
          }),
          ui::label({.text = anda.total, .fontSize = 12.0F * s, .color = e::tintaCalma(), .maxLines = 1})
      ));
      barra.mostrado = anda.passado;
    }

    const bool tocando = jogador->playbackStatus == "Playing";
    const auto repete = mpris.loopStatusActive();
    const std::string modo = repete.value_or("None");
    auto botoes = ui::row({.align = FlexAlign::Center, .gap = 9.0F * s});
    botoes->addChild(redondo("media-prev", "Voltar", 36.0F, false, false, jogador->canGoPrevious, s, apertou, [&mpris] {
      (void)mpris.previousActive();
    }));
    botoes->addChild(redondo(
        tocando ? "media-pause" : "media-play", tocando ? "Pausar" : "Tocar", 46.0F, true, false, true, s, apertou,
        [&mpris] { (void)mpris.playPauseActive(); }
    ));
    botoes->addChild(redondo("media-next", "Passar", 36.0F, false, false, jogador->canGoNext, s, apertou, [&mpris] {
      (void)mpris.nextActive();
    }));
    botoes->addChild(redondo(
        modo == "Track" ? "repeat-once" : "repeat",
        modo == "Track" ? "Repetindo esta faixa" : modo == "Playlist" ? "Repetindo a lista toda" : "Repetir", 36.0F,
        false, modo != "None", repete.has_value(), s, apertou,
        [&mpris, modo] {
          (void)mpris.setLoopStatusActive(modo == "None" ? "Playlist" : modo == "Playlist" ? "Track" : "None");
        }
    ));
    auto linha =
        ui::row({.align = FlexAlign::Center, .gap = kVao * s}, std::move(quadro), std::move(texto), std::move(botoes));
    return envolver(ui::column({.align = FlexAlign::Stretch}, std::move(linha)), t, s, std::move(aoClicar));
  }

  // o anel mostra quanto falta na última hora; antes disso fica só o trilho
  std::unique_ptr<InputArea> paginaProximo(const Proximo& p, float s, std::function<void()> aoClicar) {
    const Tamanho t = tamanho(Assunto::Proximo);
    const float larg = t.largura - 2.0F * kMargem - kAnel - kVao;
    auto disco = ui::row({
        .align = FlexAlign::Center,
        .justify = FlexJustify::Center,
        .minWidth = kAnel * s,
        .minHeight = kAnel * s,
        .width = kAnel * s,
        .height = kAnel * s,
    });
    r::poco(*disco, kAnel * 0.5F * s);
    auto anel = std::make_unique<Ring>();
    anel->setParticipatesInLayout(false);
    anel->setHitTestVisible(false);
    anel->setSize(kAnel * s, kAnel * s);
    anel->setThickness(4.0F * s);
    anel->setTrack(e::fio());
    anel->setFill(colorSpecFromRole(ColorRole::Primary));
    anel->setProgress(p.fracaoDaHora);
    disco->addChild(std::move(anel));
    disco->addChild(ui::column(
        {.align = FlexAlign::Center, .gap = 0.0F},
        ui::label({
            .text = p.numero,
            .fontSize = 25.0F * s,
            .fontWeight = FontWeight::Normal,
            .fontFamily = std::string(e::kLetraTitulo),
            .color = e::tinta(),
            .maxLines = 1,
        }),
        ui::label({.text = p.unidade, .fontSize = 11.5F * s, .color = e::tintaCalma(), .maxLines = 1})
    ));
    auto texto = ui::column(
        {.align = FlexAlign::Start, .justify = FlexJustify::Center, .gap = 3.0F * s, .flexGrow = 1.0F},
        titulo(p.titulo, larg, s, p.depois.empty() ? 2 : 1), detalhe(p.horario, larg, s)
    );
    if (!p.depois.empty()) {
      texto->addChild(detalhe(p.depois, larg, s));
    }
    auto linha = ui::row({.align = FlexAlign::Center, .gap = kVao * s}, std::move(disco), std::move(texto));
    return envolver(ui::column({.align = FlexAlign::Stretch}, std::move(linha)), t, s, std::move(aoClicar));
  }

} // namespace norvald::espiada
