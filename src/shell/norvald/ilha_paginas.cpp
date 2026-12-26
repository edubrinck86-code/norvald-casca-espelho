#include "shell/norvald/ilha_paginas.h"

#include "core/deferred_call.h"
#include "shell/norvald/clima_ficha.h"
#include "shell/norvald/musica_site.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/relevo.h"
#include "shell/norvald/repetir_faixa.h"
#include "shell/norvald/tocando_agora.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"
#include "ui/controls/image.h"
#include "ui/controls/label.h"
#include "ui/controls/progress_bar.h"
#include "ui/controls/ring.h"

#include <algorithm>
#include <chrono>
#include <format>

namespace e = norvald::estilo;

namespace norvald::ilha {

  namespace {

    // A página ocupa a largura do assunto; o texto de dentro nunca muda de tamanho com a mola.
    std::unique_ptr<InputArea> envolver(std::unique_ptr<Flex> miolo, Tamanho t, float s, const Gancho& g,
                                        std::function<void()> aoClicar) {
      const float altura = t.altura - kTopoPagina;
      miolo->setSize((t.largura - 2.0F * kMargem) * s, altura * s);
      miolo->setPosition(kMargem * s, 0.0F);
      auto area = ui::inputArea({.width = t.largura * s, .height = altura * s, .participatesInLayout = false,
                                 .onEnter = [g](const InputArea::PointerData&) { g.entrou(); },
                                 .onLeave = [g] { g.saiu(); },
                                 .onClick = [aoClicar](const InputArea::PointerData&) { DeferredCall::callLater(aoClicar); }});
      area->addChild(std::move(miolo));
      return area;
    }

    std::unique_ptr<Label> titulo(const std::string& texto, float largura, float s, int linhas = 1) {
      return ui::label({.text = texto, .fontSize = e::tTitulo * s, .fontFamily = std::string(e::fonteSerifa),
                        .color = e::tinta(), .maxWidth = largura * s, .maxLines = linhas});
    }

    std::unique_ptr<Label> detalhe(const std::string& texto, float largura, float s) {
      return ui::label({.text = texto, .fontSize = e::tCorpo * s, .color = e::tinta2(), .maxWidth = largura * s,
                        .maxLines = 1});
    }

    // Botão redondo do Tocando: tecla em relevo; a principal é de cobre, a ligada (repetindo) fica afundada; sem uso, apagada.
    std::unique_ptr<Flex> redondo(const char* glifo, const char* dica, float tamanho, bool principal, bool ligado, bool vale, float s,
                                  const Gancho& g, std::function<void()> acao) {
      const float lado = tamanho * s;
      const auto fundo = principal ? e::cobre() : relevo::tecla();
      const auto repouso = ligado ? relevo::fundo(0.7F) : relevo::alto(0.7F);
      const auto cor = !vale ? e::tinta3() : principal ? e::sobreDestaque() : ligado ? e::cobreClaro() : e::tinta();
      auto botao = ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center, .fill = fundo,
                            .radius = lado * 0.5F, .width = lado, .height = lado});
      botao->setBackgroundFinish(repouso);
      Flex* ptr = botao.get();
      botao->addChild(ui::glyph({.glyph = glifo, .glyphSize = e::iTexto * s, .color = cor}));
      if (!vale) {
        botao->setOpacity(0.45F);
        return botao;
      }
      botao->addChild(ui::inputArea(
          {.tooltip = dica, .x = 0.0F, .y = 0.0F, .width = lado, .height = lado, .participatesInLayout = false,
           .onEnter = [ptr, g, principal](const InputArea::PointerData&) {
             ptr->setFill(principal ? e::cobreClaro() : relevo::teclaHover());
             PanelManager::instance().requestRedraw();
             if (g.entrou) {
               g.entrou();
             }
           },
           .onLeave = [ptr, g, fundo, repouso] {
             ptr->setFill(fundo);
             ptr->setBackgroundFinish(repouso);
             PanelManager::instance().requestRedraw();
             if (g.saiu) {
               g.saiu();
             }
           },
           .onPress = [ptr, repouso](const InputArea::PointerData& d) {
             ptr->setBackgroundFinish(d.pressed ? relevo::fundo(0.7F) : repouso);
             PanelManager::instance().requestRedraw();
           },
           // o comando roda depois do clique: o cartão é refeito quando o player responde
           .onClick = [acao = std::move(acao)](const InputArea::PointerData&) { DeferredCall::callLater(acao); }}
      ));
      return botao;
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

  std::unique_ptr<InputArea> paginaAviso(const Notification& n, const Acoes& acoes, float s, const Gancho& g,
                                         std::function<void()> aoClicar, std::function<void(const std::string&)> aoAgir) {
    const Tamanho t = tamanhoDaPagina(Pagina::Aviso, !acoes.empty());
    constexpr float kSelo = 46.0F;
    const float larg = t.largura - 2.0F * kMargem - kSelo - e::e4;
    const auto tom = tomDoAviso(n);
    auto selo = ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center, .width = kSelo * s, .height = kSelo * s});
    relevo::poco(*selo, kSelo * 0.5F * s, 0.8F);
    selo->setBackgroundFinish(relevo::juntar(relevo::fundo(0.8F), relevo::brilho(tom, true, 10.0F * s)));
    selo->addChild(ui::glyph({.glyph = "bell", .glyphSize = e::iLista * s, .color = relevo::corDoAviso(tom)}));

    std::string corpo = n.body;
    std::ranges::replace(corpo, '\n', ' ');
    const bool temTitulo = !n.summary.empty();
    auto texto = ui::column({.align = FlexAlign::Start, .gap = 2 * s, .flexGrow = 1.0F});
    texto->addChild(titulo(temTitulo ? n.summary : corpo, larg, s, temTitulo && !corpo.empty() ? 1 : 2));
    if (temTitulo && !corpo.empty()) {
      texto->addChild(detalhe(corpo, larg, s));
    }
    texto->addChild(ui::label({.text = n.appName, .fontSize = e::tLegenda * s, .color = e::tinta3(),
                               .maxWidth = larg * s, .maxLines = 1}));
    auto miolo = ui::column({.align = FlexAlign::Stretch, .gap = e::e3 * s});
    miolo->addChild(ui::row({.align = FlexAlign::Center, .gap = e::e4 * s}, std::move(selo), std::move(texto)));
    if (!acoes.empty()) {
      auto linha = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s});
      linha->addChild(ui::row({.width = (kSelo + e::e2) * s}));
      bool principal = true;
      for (const auto& [chave, rotulo] : acoes) {
        linha->addChild(ui::button({.text = rotulo, .fontSize = e::tCorpo * s, .paddingV = e::rGrupo * s,
                                    .paddingH = e::e4 * s, .radius = e::alturaBotao * 0.5F * s,
                                    .onClick = [aoAgir, chave] { DeferredCall::callLater([aoAgir, chave] { aoAgir(chave); }); },
                                    .onEnter = g.entrou, .onLeave = g.saiu,
                                    .configure = [principal](Button& b) { relevo::tecla(b, principal, 0.7F); }}));
        principal = false;
      }
      miolo->addChild(std::move(linha));
    }
    return envolver(std::move(miolo), t, s, g, std::move(aoClicar));
  }

  // capa grande, faixa e artista, o tempo (só mostra, 22/12) e as teclas
  std::unique_ptr<InputArea> paginaTocando(MprisService& mpris, float s, const Gancho& g, CapaPendente& capa,
                                           BarraDoTempo& tempo, std::function<void()> aoClicar) {
    const Tamanho t = tamanhoDaPagina(Pagina::Tocando);
    const auto jogador = mpris.activePlayer();
    const TextoTocando tx = textoTocando(jogador);
    constexpr float kTeclas = 36.0F * 3.0F + 46.0F + 3.0F * 9.0F;
    const float larg = t.largura - 2.0F * kMargem - kCapa - kTeclas - 2.0F * e::e4;

    auto quadro = ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center, .radius = e::raioCartao * s,
                           .width = kCapa * s, .height = kCapa * s});
    quadro->setFill(relevo::pedra());
    quadro->setBackgroundFinish(relevo::alto());
    if (!capa.caminho.empty()) {
      auto img = std::make_unique<Image>();
      capa.imagem = img.get();
      img->setFrameSize(kCapa * s, kCapa * s);
      img->setFit(ImageFit::Cover);
      img->setRadius(e::raioCartao * s);
      quadro->addChild(std::move(img));
    } else {
      quadro->addChild(ui::glyph({.glyph = "music", .glyphSize = 32.0F * s, .color = e::cobreClaro()}));
    }

    auto texto = ui::column({.align = FlexAlign::Stretch, .justify = FlexJustify::Center, .gap = 2 * s, .width = larg * s});
    texto->addChild(titulo(tx.titulo, larg, s));
    texto->addChild(detalhe(tx.detalhe, larg, s));
    if (!jogador.has_value()) {
      return envolver(ui::row({.align = FlexAlign::Center, .gap = e::e4 * s}, std::move(quadro), std::move(texto)), t, s, g,
                      std::move(aoClicar));
    }
    if (const auto anda = tempoAgora(mpris, *jogador); anda.ha) {
      texto->addChild(ui::row({.height = e::rGrupo * s}));
      texto->addChild(ui::progressBar({.out = &tempo.barra, .fill = e::cobre(), .track = relevo::poco(), .radius = 3 * s,
                                       .progress = anda.fracao, .width = larg * s, .height = 6 * s}));
      texto->addChild(ui::row({.align = FlexAlign::Center},
                              ui::label({.out = &tempo.passado, .text = anda.passado, .fontSize = e::tLegenda * s,
                                         .color = e::tinta3(), .minWidth = 46.0F * s, .maxLines = 1}),
                              ui::row({.flexGrow = 1.0F}),
                              ui::label({.text = anda.total, .fontSize = e::tLegenda * s, .color = e::tinta3(), .maxLines = 1})));
      tempo.mostrado = anda.passado;
    }

    const bool pelaCasca = RepetirFaixa::instancia().ligado(jogador->busName);
    const auto comLoop = comSite(*jogador, MusicaSite::instancia().estado());
    const Repeticao rep = repeticaoDe(comLoop, pelaCasca);
    const bool podeRepetir = proximaRepeticao(comLoop, pelaCasca).has_value();
    auto botoes = ui::row({.align = FlexAlign::Center, .gap = 9.0F * s});
    botoes->addChild(redondo("media-prev", "Voltar", 36, false, false, jogador->canGoPrevious, s, g,
                             [&mpris] { (void)mpris.previousActive(); }));
    botoes->addChild(redondo(tx.tocando ? "media-pause" : "media-play", tx.tocando ? "Pausar" : "Tocar", 46, true, false, true,
                             s, g, [&mpris] { (void)mpris.playPauseActive(); }));
    botoes->addChild(redondo("media-next", "Passar", 36, false, false, jogador->canGoNext, s, g,
                             [&mpris] { (void)mpris.nextActive(); }));
    botoes->addChild(redondo(rep == Repeticao::Faixa ? "repeat-once" : "repeat",
                             rep == Repeticao::Faixa ? "Repetindo esta faixa"
                                 : rep == Repeticao::Lista ? "Repetindo a lista toda" : "Repetir",
                             36, false, rep != Repeticao::Nao, podeRepetir, s, g, [&mpris] {
                               RepetirFaixa::instancia().alternar(mpris);
                               PanelManager::instance().refreshPanel("ilha");
                             }));
    auto miolo = ui::row({.align = FlexAlign::Center, .gap = e::e4 * s}, std::move(quadro), std::move(texto), std::move(botoes));
    auto coluna = ui::column({.align = FlexAlign::Stretch}, std::move(miolo));
    return envolver(std::move(coluna), t, s, g, std::move(aoClicar));
  }

  // o anel mostra quanto falta na última hora; antes disso, fica só o trilho
  std::unique_ptr<InputArea> paginaProximo(const FichaProximo& f, float s, const Gancho& g, std::function<void()> aoClicar) {
    const Tamanho t = tamanhoDaPagina(Pagina::Proximo);
    constexpr float kAnel = 78.0F;
    const float larg = t.largura - 2.0F * kMargem - kAnel - e::e4;
    auto disco = ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center, .width = kAnel * s, .height = kAnel * s});
    relevo::poco(*disco, kAnel * 0.5F * s);
    auto anel = std::make_unique<Ring>();
    anel->setParticipatesInLayout(false);
    anel->setHitTestVisible(false);
    anel->setSize(kAnel * s, kAnel * s);
    anel->setThickness(4.0F * s);
    anel->setTrack(e::linha());
    anel->setFill(e::cobre());
    anel->setProgress(f.fracaoDaHora);
    disco->addChild(std::move(anel));
    disco->addChild(ui::column({.align = FlexAlign::Center, .gap = 0.0F},
                               ui::label({.text = f.numero, .fontSize = e::tDisplay * 0.86F * s,
                                          .fontFamily = std::string(e::fonteSerifa), .color = e::tinta()}),
                               ui::label({.text = f.unidade, .fontSize = e::tLegenda * s, .color = e::tinta3()})));
    auto texto = ui::column({.align = FlexAlign::Start, .justify = FlexJustify::Center, .gap = 3 * s, .flexGrow = 1.0F});
    texto->addChild(titulo(f.titulo, larg, s, f.depois.empty() ? 2 : 1));
    texto->addChild(detalhe(f.horario, larg, s));
    if (!f.depois.empty()) {
      texto->addChild(detalhe(f.depois, larg, s));
    }
    auto coluna = ui::column({.align = FlexAlign::Stretch},
                             ui::row({.align = FlexAlign::Center, .gap = e::e4 * s}, std::move(disco), std::move(texto)));
    return envolver(std::move(coluna), t, s, g, std::move(aoClicar));
  }

  std::unique_ptr<InputArea> paginaDia(const WeatherService& clima, float s, const Gancho& g, std::function<void()> aoClicar) {
    const Tamanho t = tamanhoDaPagina(Pagina::Dia);
    const float larg = t.largura - 2.0F * kMargem;
    const auto& w = clima.snapshot();
    const auto doze = proximasHoras(w.forecastHours, w.current.timeIso, 12);
    const auto chuva = std::ranges::find_if(doze, [](const auto& h) { return codigoDeChuva(h.weatherCode); });
    const std::string frase = chuva == doze.end() ? std::string("Sem chuva nas próximas horas")
        : chuva == doze.begin()                   ? WeatherService::descriptionForCode(chuva->weatherCode) + " agora"
                                : std::format("{} às {} h", WeatherService::descriptionForCode(chuva->weatherCode),
                                              std::stoi(horaDoIso(chuva->timeIso)));
    auto poco = ui::row({.align = FlexAlign::Stretch, .padding = e::rGrupo * s});
    relevo::poco(*poco, e::raioPainel * 0.8F * s);
    const float casa = (larg - 2.0F * e::rGrupo) / 5.0F;
    for (std::size_t i = 0; i < std::min<std::size_t>(5, doze.size()); ++i) {
      const auto& h = doze[i];
      const bool molhada = codigoDeChuva(h.weatherCode);
      auto hora = ui::column({.align = FlexAlign::Center, .gap = 3 * s, .paddingV = e::rGrupo * s, .radius = e::raioLinha * s,
                              .width = casa * s},
                             ui::label({.text = std::format("{} h", std::stoi(horaDoIso(h.timeIso))),
                                        .fontSize = e::tLegenda * s, .color = e::tinta3()}),
                             ui::glyph({.glyph = std::string(WeatherService::glyphForCode(h.weatherCode, h.isDay)),
                                        .glyphSize = e::iLista * s, .color = molhada ? e::cobreClaro() : e::tinta2()}),
                             ui::label({.text = std::format("{:.0f}°", clima.displayTemperature(h.temperatureC)),
                                        .fontSize = e::tSubtitulo * s, .color = e::tinta()}));
      if (molhada) {
        hora->setFill(relevo::tecla());
        hora->setBackgroundFinish(relevo::alto(0.6F));
      }
      poco->addChild(std::move(hora));
    }
    auto miolo = ui::column({.align = FlexAlign::Stretch, .gap = e::e3 * s}, titulo(frase, larg, s), std::move(poco));
    return envolver(std::move(miolo), t, s, g, std::move(aoClicar));
  }

} // namespace norvald::ilha
