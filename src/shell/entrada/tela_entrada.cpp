#include "shell/entrada/tela_entrada.h"

#include "core/ui_phase.h"
#include "render/core/renderer.h"
#include "render/render_context.h"
#include "dbus/upower/upower_service.h"
#include "shell/entrada/texto_entrada.h"
#include "shell/lockscreen/lockscreen_relogio_texto.h"
#include "shell/norvald/botao_cobre.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "ui/builders.h"
#include "ui/controls/button.h"
#include "ui/controls/flex.h"
#include "ui/controls/glyph.h"
#include "ui/controls/image.h"
#include "ui/controls/label.h"
#include "wayland/wayland_connection.h"

#include <algorithm>
#include <ctime>

namespace norvald::entrada {

  namespace {
    namespace e = norvald::estilo;
    // medidas do protótipo aprovado (docs/os/v4/entrada/prototipo-chromeos.html, 24/12/2026)
    constexpr float kRetrato = 104.0F;
    constexpr float kLetra = 46.0F;
    constexpr float kLarguraCampo = 312.0F;
    constexpr float kAlturaCampo = 44.0F;
    constexpr float kIr = 40.0F;
    constexpr float kFolgaIr = 10.0F;
    constexpr float kPilula = 38.0F;
    // o conjunto termina aqui, em parte da altura da tela: logo abaixo começa o cavaleiro do papel de parede
    constexpr float kBaseDoCentro = 0.44F;
    constexpr float kNome = 46.0F;
    constexpr std::size_t kMaisPontos = 24; // mais que isso não diz nada e estoura o campo

    std::tm agora() {
      const std::time_t t = std::time(nullptr);
      std::tm tm{};
      ::localtime_r(&t, &tm);
      return tm;
    }

    Button::ButtonPalette paletaOpaca() {
      auto paleta = norvald::paletas::cartao();
      paleta.normal.bg = e::opaco();
      paleta.normal.border = e::aro();
      paleta.hover.bg = e::opacoHover();
      paleta.pressed.bg = e::opaco();
      return paleta;
    }

    std::string pontos(std::size_t n) {
      std::string s;
      for (std::size_t i = 0; i < std::min(n, kMaisPontos); ++i) {
        s += "•";
      }
      return s;
    }
  } // namespace

  TelaEntrada::TelaEntrada(
      WaylandConnection& wayland, RenderContext& render, wl_output* saida, AcoesTela acoes, std::string fundo
  )
      : m_wayland(wayland), m_render(render), m_saida(saida), m_acoes(std::move(acoes)), m_fundo(std::move(fundo)) {}

  TelaEntrada::~TelaEntrada() {
    m_entrada.setSceneRoot(nullptr);
    m_superficie.reset();
  }

  bool TelaEntrada::abrir() {
    LayerSurfaceConfig cfg{
        .nameSpace = "norvald_entrada",
        .layer = LayerShellLayer::Overlay,
        .anchor = LayerShellAnchor::Top | LayerShellAnchor::Bottom | LayerShellAnchor::Left | LayerShellAnchor::Right,
        .exclusiveZone = -1,
        .keyboard = LayerShellKeyboard::Exclusive,
    };
    m_superficie = std::make_unique<LayerSurface>(m_wayland, cfg);
    if (!m_superficie->initialize(m_saida)) {
      return false;
    }
    montar();
    m_entrada.setSceneRoot(&m_raiz);
    m_entrada.setCursorShapeCallback([this](std::uint32_t serial, std::uint32_t forma) {
      m_wayland.setCursorShape(serial, forma);
    });
    m_superficie->setAnimationManager(&m_animacoes);
    m_superficie->setPrepareFrameCallback([this](bool, bool) { arrumar(); });
    m_superficie->setRenderContext(&m_render);
    m_superficie->setSceneRoot(&m_raiz);
    m_superficie->requestLayout();
    return true;
  }

  void TelaEntrada::montar() {
    m_raiz.addChild(ui::box({.fill = colorSpecFromRole(ColorRole::Surface), .configure = [](Box& b) {
                               b.setZIndex(-3);
                             }}));
    if (!m_fundo.empty()) {
      auto imagem = std::make_unique<Image>();
      imagem->setFit(ImageFit::Cover);
      imagem->setZIndex(-2);
      m_imagem = imagem.get();
      m_raiz.addChild(std::move(imagem));
    }
    // sem véu nem desfoque (24/12/2026): a imagem aparece inteira, e quem garante a leitura são os cartões cheios
    montarCentro();
    montarRodape();
  }

  void TelaEntrada::montarCentro() {
    auto centro = ui::flex(FlexDirection::Vertical, {.out = &m_centro, .align = FlexAlign::Center});

    auto retrato = ui::flex(
        FlexDirection::Horizontal,
        {.align = FlexAlign::Center,
         .justify = FlexJustify::Center,
         .fill = e::opaco(),
         .radius = kRetrato * 0.5F,
         .border = e::aroCheio(),
         .borderWidth = 1.5F,
         .width = kRetrato,
         .height = kRetrato}
    );
    retrato->addChild(ui::label(
        {.out = &m_letra, .fontSize = kLetra, .fontFamily = std::string(e::fonteSerifa), .color = e::tinta()}
    ));
    centro->addChild(std::move(retrato));
    centro->addChild(ui::node({.width = 1.0F, .height = e::rBloco}));
    auto nome = ui::flex(
        FlexDirection::Horizontal,
        {.align = FlexAlign::Center,
         .paddingH = e::rCartao,
         .fill = e::opaco(),
         .radius = kNome * 0.5F,
         .border = e::aro(),
         .height = kNome}
    );
    nome->addChild(ui::label(
        {.out = &m_nome, .fontSize = e::tDisplay, .fontFamily = std::string(e::fonteSerifa), .color = e::tinta(),
         .maxLines = 1}
    ));
    centro->addChild(std::move(nome));
    centro->addChild(ui::button({
        .out = &m_trocar,
        .text = std::string("Trocar de pessoa"),
        .fontSize = e::tCorpo,
        .controlHeight = e::alturaBotaoCompacto,
        .customPalette = paletaOpaca(),
        .paddingH = e::respiroBotaoCompacto,
        .radius = e::alturaBotaoCompacto * 0.5F,
        .visible = false,
        .participatesInLayout = false,
        .onClick = [this] { m_acoes.trocarUsuario(); },
    }));
    centro->addChild(ui::node({.width = 1.0F, .height = e::rBloco}));

    auto linha = ui::flex(FlexDirection::Horizontal, {.align = FlexAlign::Center, .gap = kFolgaIr});
    // o peso do botão à direita não pode tirar o campo do eixo do nome
    linha->addChild(ui::node({.width = kIr, .height = 1.0F})); // box sem cor nasce preto
    auto campo = ui::flex(
        FlexDirection::Horizontal,
        {.align = FlexAlign::Center,
         .gap = e::rGrupo,
         .paddingH = e::rBloco,
         .fill = e::opaco(),
         .radius = kAlturaCampo * 0.5F,
         .border = e::aro(),
         .width = kLarguraCampo,
         .height = kAlturaCampo}
    );
    campo->addChild(ui::glyph({.glyph = "lock", .glyphSize = e::iBotao, .color = e::tinta2()}));
    campo->addChild(ui::label(
        {.out = &m_campo, .text = std::string("Senha"), .fontSize = e::tSubtitulo, .maxLines = 1, .flexGrow = 1.0F}
    ));
    campo->addChild(ui::button({
        .out = &m_olho,
        .glyph = std::string("eye"),
        .glyphSize = e::iBotao,
        .controlHeight = e::alturaBotaoCompacto,
        .customPalette = norvald::paletas::icone(),
        .paddingH = 6.0F,
        .radius = e::alturaBotaoCompacto * 0.5F,
        .onClick = [this] { m_acoes.verSenha(); },
    }));
    linha->addChild(std::move(campo));
    linha->addChild(ui::button({
        .out = &m_entrar,
        .glyph = std::string("arrow-right"),
        .glyphSize = 18.0F,
        .contentAlign = ButtonContentAlign::Center,
        .customPalette = norvald::efeito::paletaBotao(true),
        .padding = 0.0F,
        .radius = kIr * 0.5F,
        .width = kIr,
        .height = kIr,
        .onClick = [this] { m_acoes.entrar(); },
    }));
    centro->addChild(std::move(linha));
    m_raiz.addChild(std::move(centro));

    // fora da coluna: um aviso que aparece não pode empurrar o campo em que a pessoa digita
    auto aviso = ui::flex(
        FlexDirection::Horizontal,
        {.out = &m_cartaoAviso,
         .align = FlexAlign::Center,
         .paddingV = e::rGrupo,
         .paddingH = e::rBloco,
         .fill = e::opaco(),
         .radius = e::raioFlutuante,
         .border = e::aro(),
         .visible = false}
    );
    aviso->addChild(ui::label({
        .out = &m_aviso,
        .fontSize = e::tCorpo,
        .maxWidth = kLarguraCampo + 2.0F * kIr,
        .maxLines = 3,
        .textAlign = TextAlign::Center,
    }));
    m_raiz.addChild(std::move(aviso));
  }

  void TelaEntrada::montarRodape() {
    auto pilula = [](Button** saida, std::string glifo, std::string texto, std::function<void()> ao) {
      return ui::button({
          .out = saida,
          .text = std::move(texto),
          .glyph = std::move(glifo),
          .fontSize = e::tCorpo,
          .glyphSize = e::iBotao,
          .controlHeight = kPilula,
          .customPalette = paletaOpaca(),
          .paddingH = e::rBloco,
          .gap = e::rGrupo,
          .radius = kPilula * 0.5F,
          .onClick = std::move(ao),
      });
    };
    auto esquerda = ui::flex(
        FlexDirection::Horizontal, {.out = &m_acoesRodape, .align = FlexAlign::Center, .gap = e::rGrupo}
    );
    esquerda->addChild(pilula(&m_desligar, "power", "Desligar", [this] { m_acoes.desligar(); }));
    esquerda->addChild(pilula(&m_reiniciar, "refresh", "Reiniciar", [this] { m_acoes.reiniciar(); }));
    esquerda->addChild(pilula(nullptr, "terminal-2", "Tela de texto", [this] { m_acoes.telaDeTexto(); }));
    esquerda->addChild(pilula(&m_sessao, "device-desktop", "", [this] { m_acoes.trocarSessao(); }));
    m_raiz.addChild(std::move(esquerda));

    auto mostrador = [] {
      return ui::flex(
          FlexDirection::Horizontal,
          {.align = FlexAlign::Center,
           .gap = e::rGrupo,
           .paddingH = e::rBloco,
           .fill = e::opaco(),
           .radius = kPilula * 0.5F,
           .border = e::aro(),
           .height = kPilula}
      );
    };
    auto direita = ui::flex(
        FlexDirection::Horizontal, {.out = &m_sinaisRodape, .align = FlexAlign::Center, .gap = e::rGrupo}
    );
    auto data = mostrador();
    data->addChild(ui::label({.out = &m_data, .fontSize = e::tCorpo, .color = e::tinta()}));
    direita->addChild(std::move(data));
    auto sinais = mostrador();
    sinais->addChild(ui::glyph({.out = &m_wifi, .glyph = "wifi", .glyphSize = e::iBotao, .color = e::tinta()}));
    sinais->addChild(ui::glyph({.out = &m_bateria, .glyph = "battery", .glyphSize = e::iBotao, .color = e::tinta()}));
    sinais->addChild(ui::label({.out = &m_hora, .fontSize = e::tCorpo, .color = e::tinta()}));
    direita->addChild(std::move(sinais));
    m_raiz.addChild(std::move(direita));
  }

  void TelaEntrada::mostrar(const EstadoTela& estado) {
    m_estado = estado;
    if (m_superficie != nullptr) {
      m_superficie->requestLayout();
    }
  }

  void TelaEntrada::arrumar() {
    const auto largura = static_cast<float>(m_superficie->width());
    const auto altura = static_cast<float>(m_superficie->height());
    if (largura <= 0.0F || altura <= 0.0F || m_centro == nullptr) {
      return;
    }
    m_render.makeCurrent(m_superficie->renderTarget());
    Renderer& renderer = m_superficie->renderTarget().renderer();
    UiPhaseScope fase(UiPhase::Layout);

    m_letra->setText(texto::inicial(m_estado.usuario));
    m_nome->setText(m_estado.usuario);
    m_trocar->setVisible(m_estado.variosUsuarios);
    m_trocar->setParticipatesInLayout(m_estado.variosUsuarios);
    if (m_estado.ocultos > 0) {
      m_campo->setText(pontos(m_estado.ocultos));
      m_campo->setColor(e::tinta());
    } else if (!m_estado.aberto.empty()) {
      m_campo->setText(texto::fim(m_estado.aberto, kMaisPontos));
      m_campo->setColor(e::tinta());
    } else {
      m_campo->setText(m_estado.pergunta);
      m_campo->setColor(e::tinta2());
    }
    m_olho->setGlyph(m_estado.vendo ? "eye-off" : "eye");
    const bool temOlho = m_estado.secreta && (m_estado.vendo || m_estado.ocultos > 0);
    m_olho->setVisible(temOlho);
    m_olho->setParticipatesInLayout(temOlho);
    m_aviso->setText(m_estado.ocupada ? std::string("Entrando...") : m_estado.aviso);
    m_aviso->setColor(m_estado.erro ? e::erro() : e::tinta2());
    m_cartaoAviso->setVisible(m_estado.ocupada || !m_estado.aviso.empty());
    m_entrar->setEnabled(!m_estado.ocupada);
    m_sessao->setText("Sessão: " + m_estado.sessao);
    m_sessao->setVisible(m_estado.variasSessoes);
    m_sessao->setParticipatesInLayout(m_estado.variasSessoes);
    m_reiniciar->setText(m_estado.confirmaReiniciar ? "Confirmar: reiniciar" : "Reiniciar");
    m_desligar->setText(m_estado.confirmaDesligar ? "Confirmar: desligar" : "Desligar");

    const std::tm tm = agora();
    m_horaVista = lockscreen::relogio_texto::hora(tm);
    m_hora->setText(m_horaVista);
    m_data->setText(texto::dataCurta(tm));
    const bool temWifi = m_sinais.wifi.has_value();
    m_wifi->setGlyph(m_sinais.wifi.value_or(false) ? "wifi" : "wifi-off");
    m_wifi->setVisible(temWifi);
    m_wifi->setParticipatesInLayout(temWifi);
    const bool temBateria = m_sinais.bateria.has_value();
    m_bateria->setGlyph(batteryGlyphName(
        m_sinais.bateria.value_or(0.0), m_sinais.carregando ? BatteryState::Charging : BatteryState::Discharging
    ));
    m_bateria->setVisible(temBateria);
    m_bateria->setParticipatesInLayout(temBateria);

    m_raiz.setSize(largura, altura);
    for (const auto& filho : m_raiz.children()) {
      if (filho->zIndex() < 0) {
        filho->setSize(largura, altura);
      }
    }
    if (m_imagem != nullptr && m_imagem->sourcePath().empty()) {
      m_imagem->setAsyncReadyCallback([this] { m_superficie->requestRedraw(); });
      (void)m_imagem->setSourceFile(renderer, m_fundo);
    }

    const auto livre = LayoutConstraints::available(largura, altura);
    const LayoutSize esquerda = m_acoesRodape->measure(renderer, livre);
    const LayoutSize direita = m_sinaisRodape->measure(renderer, livre);
    const float yRodape = altura - kPilula - e::rBloco;
    m_acoesRodape->arrange(renderer, LayoutRect{e::rBloco, yRodape, esquerda.width, esquerda.height});
    m_sinaisRodape->arrange(
        renderer, LayoutRect{largura - direita.width - e::rBloco, yRodape, direita.width, direita.height}
    );
    const LayoutSize centro = m_centro->measure(renderer, livre);
    const float yCentro = std::max(e::rBloco, altura * kBaseDoCentro - centro.height);
    m_centro->arrange(renderer, LayoutRect{(largura - centro.width) * 0.5F, yCentro, centro.width, centro.height});
    const LayoutSize aviso = m_cartaoAviso->measure(renderer, livre);
    m_cartaoAviso->arrange(
        renderer,
        LayoutRect{(largura - aviso.width) * 0.5F, yCentro + centro.height + e::rBloco, aviso.width, aviso.height}
    );
    m_desenhada = true;
  }

  void TelaEntrada::conferirSinais(const SinaisMaquina& sinais) {
    if (m_superficie == nullptr || (sinais == m_sinais && lockscreen::relogio_texto::hora(agora()) == m_horaVista)) {
      return;
    }
    m_sinais = sinais;
    m_superficie->requestLayout();
  }

  bool TelaEntrada::ponteiro(const PointerEvent& ev) {
    if (m_superficie == nullptr || ev.surface != m_superficie->wlSurface()) {
      return false;
    }
    const auto x = static_cast<float>(ev.sx);
    const auto y = static_cast<float>(ev.sy);
    switch (ev.type) {
    case PointerEvent::Type::Enter:
      m_entrada.pointerEnter(x, y, ev.serial);
      break;
    case PointerEvent::Type::Leave:
      m_entrada.pointerLeave();
      break;
    case PointerEvent::Type::Motion:
      m_entrada.pointerMotion(x, y, ev.serial);
      break;
    case PointerEvent::Type::Button:
      m_entrada.pointerButton(x, y, ev.button, ev.pressed, ev.serial, ev.time, ev.touch);
      break;
    case PointerEvent::Type::Axis:
      break;
    }
    if (m_superficie != nullptr && (m_raiz.paintDirty() || m_raiz.layoutDirty())) {
      m_superficie->requestRedraw();
    }
    return true;
  }

} // namespace norvald::entrada
