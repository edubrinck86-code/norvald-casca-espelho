#include "shell/norvald/espacos_faixa.h"

#include "render/animation/animation_manager.h"
#include "shell/norvald/aro_espaco.h"
#include "shell/norvald/espacos_nomes.h"
#include "shell/norvald/espacos_panel.h"
#include "shell/norvald/markdown_trechos.h"
#include "shell/norvald/norvald_estilo.h"
#include "ui/builders.h"

#include <algorithm>
#include <array>
#include <format>
#include <numbers>

namespace e = norvald::estilo;

namespace norvald::faixa {

  namespace {
    constexpr float kAltura = 48.0F;
    constexpr float kFio = 37.0F;     // onde o fio passa, de cima para baixo
    constexpr float kNome = 34.0F;    // o nome fica no meio desta altura, acima do fio (Button centraliza sem ver o recuo)
    constexpr float kLosango = 7.0F;  // lado; girado, ~10 de ponta a ponta
    constexpr float kVao = 10.0F;     // do centro do losango até o traço
    constexpr std::size_t kEspalha = 4; // com menos que isto, espalhar deixaria os nomes perdidos na faixa

    Button::ButtonPalette semFundo() {
      Button::ButtonPalette p;
      p.normal = {.bg = e::transparente(), .border = e::transparente(), .label = e::tinta3()};
      p.hover = {.bg = e::transparente(), .border = e::transparente(), .label = e::cobre()};
      p.pressed = p.hover;
      p.disabled = p.normal;
      return p;
    }

    // Caslon em itálico, reto no aberto: a mesma dupla da hora e da data na pílula
    std::string nomeEmCaslon(const std::string& nome, bool aberto) {
      return std::format("<span font_family=\"{}\" style=\"{}\">{}</span>", e::fonteSerifa, aberto ? "normal" : "italic",
                         MarkdownTrechos::escapar(nome));
    }

    std::unique_ptr<Button> espaco(const Workspace& w, float s, float larguraNome, const std::function<void(const std::string&)>& abrir) {
      Label* rotulo = nullptr;
      const auto repouso = w.active ? e::tinta() : e::tinta2();
      const bool temPasta = EspacosNomes::instancia().de(w.name).has_value();
      const float corpo = w.active ? e::tTitulo : e::tSubtitulo;
      std::string texto = nomeEmCaslon(!temPasta && w.active ? "Atual" : nomeDoEspaco(w), w.active);
      if (temPasta || w.active) { // fechado e sem pasta: "Área 3" já diz o número
        // no mesmo rótulo do nome: os dois assentam na mesma linha de base (22/12, ele viu desalinhado)
        texto = std::format("<span font_family=\"{}\" size=\"{:.0f}%\" foreground=\"{}\">{}</span>  {}", e::fonteSerifa,
                            100.0F * e::tLegenda / corpo, formatRgbHex(resolveColorSpec(e::cobre())),
                            romano(static_cast<int>(w.index) + 1), texto);
      }
      auto nome = ui::label({.out = &rotulo, .text = std::move(texto),
                                 .fontSize = corpo * s, .color = repouso,
                                 .maxWidth = larguraNome * s, .maxLines = 1,
                                 .configure = [](Label& l) { l.setUseMarkup(true); }});
      auto b = ui::button({.contentAlign = ButtonContentAlign::Center, .customPalette = semFundo(),
                           .paddingTop = 0.0F, .paddingRight = e::rGrupo * s, .paddingBottom = 0.0F,
                           .paddingLeft = e::rGrupo * s, .height = kNome * s, .onClick = [abrir, id = w.id] { abrir(id); },
                           .onEnter = [rotulo] { rotulo->setColor(e::tinta()); },
                           .onLeave = [rotulo, repouso] { rotulo->setColor(repouso); }});
      b->addChild(ui::row({.align = FlexAlign::Center}, std::move(nome))); // na fileira o botão não pinta o rótulo com a cor dele
      return b;
    }

    std::unique_ptr<Box> pedaco(const ColorSpec& cor, float largura, float altura, float raio, Box** out) {
      return ui::box({.out = out, .fill = cor, .radius = raio, .width = largura, .height = altura,
                      .participatesInLayout = false, .configure = [](Box& b) { b.setHitTestVisible(false); }});
    }
  } // namespace

  float altura(std::size_t espacos) {
    const auto linhas = static_cast<float>(std::min<std::size_t>(2, espacos / kPorLinha + 1));
    return linhas * kAltura + (linhas - 1.0F) * e::rGrupo;
  }

  std::string romano(int numero) {
    if (numero < 1 || numero > 39) {
      return {};
    }
    static constexpr std::array<const char*, 10> kUnidade = {"", "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX"};
    return std::string(static_cast<std::size_t>(numero / 10), 'X') + kUnidade[static_cast<std::size_t>(numero % 10)];
  }

  std::unique_ptr<Flex> Espacos::montar(const std::vector<Workspace>& espacos, float s,
                                        std::function<void(const std::string&)> abrir, std::function<void()> novo) {
    soltar();
    m_escala = s;
    auto raiz = ui::column({.out = &m_raiz, .align = FlexAlign::Stretch, .gap = e::rGrupo * s});
    // poucos espaços, nome inteiro; sete numa linha, cada um com o seu quinhão (1072 = o painel sem as margens)
    const float larguraNome = std::clamp(1040.0F / static_cast<float>(std::clamp<std::size_t>(espacos.size(), 1, kPorLinha)) - 48.0F, 96.0F, 280.0F);
    const bool espalha = espacos.size() >= kEspalha;
    ColorSpec cor = e::cobre();
    for (std::size_t inicio = 0; inicio <= espacos.size(); inicio += kPorLinha) {
      auto linha = ui::row({.align = FlexAlign::Start,
                            .justify = espalha ? FlexJustify::SpaceBetween : FlexJustify::Start,
                            .gap = (espalha ? e::rGrupo : e::rCartao) * s, .height = kAltura * s});
      const std::size_t fim = std::min(inicio + kPorLinha, espacos.size());
      for (std::size_t i = inicio; i < fim; ++i) {
        const Workspace& w = espacos[i];
        Node* no = linha->addChild(espaco(w, s, larguraNome, abrir));
        m_itens.push_back({w.id, no, linha.get()});
        if (w.active) {
          m_aberto = i;
          const std::uint32_t propria = AroEspaco::instancia().corDe(nomeDoEspaco(w));
          cor = propria == kCobreEspaco ? e::cobre() : fixedColorSpec(e::rgb(propria));
        }
      }
      if (fim - inicio < kPorLinha) {
        if (!espalha) {
          linha->addChild(ui::row({.flexGrow = 1.0F}));
        }
        linha->addChild(ui::button({.glyph = "plus", .glyphSize = e::iBotao * s, .customPalette = semFundo(),
                                    .tooltip = "Novo espaço", .paddingTop = 0.0F,
                                    .paddingBottom = 0.0F, .width = 32 * s, .height = kNome * s,
                                    .onClick = novo}));
      }
      Node* no = raiz->addChild(std::move(linha));
      Box* fio = nullptr;
      raiz->addChild(pedaco(e::linha(), 0.0F, 1 * s, 0.0F, &fio));
      m_fios.push_back({no, fio});
    }
    raiz->addChild(pedaco(cor, 0.0F, 2 * s, 1 * s, &m_esquerda));
    raiz->addChild(pedaco(cor, 0.0F, 2 * s, 1 * s, &m_direita));
    raiz->addChild(pedaco(cor, kLosango * s, kLosango * s, 1 * s, &m_losango));
    m_losango->setRotation(std::numbers::pi_v<float> / 4.0F);
    return raiz;
  }

  void Espacos::marcarEm(float x, float y, float largura) {
    const float s = m_escala;
    const float meio = x + largura * 0.5F;
    const float lado = std::max(0.0F, largura * 0.5F - kVao * s);
    m_esquerda->setSize(lado, 2 * s);
    m_esquerda->setPosition(x, y - 1 * s);
    m_direita->setSize(lado, 2 * s);
    m_direita->setPosition(meio + kVao * s, y - 1 * s);
    m_losango->setPosition(meio - kLosango * 0.5F * s, y - kLosango * 0.5F * s);
  }

  void Espacos::posicionar() {
    for (const auto& [linha, fio] : m_fios) {
      fio->setSize(linha->width(), 1 * m_escala);
      fio->setPosition(linha->x(), linha->y() + (kFio - 0.5F) * m_escala);
    }
    if (m_raiz == nullptr || m_correndo || m_aberto >= m_itens.size()) {
      return;
    }
    const Item& i = m_itens[m_aberto];
    marcarEm(i.linha->x() + i.no->x(), i.linha->y() + kFio * m_escala, i.no->width());
  }

  void Espacos::correr(AnimationManager& animacoes, const std::string& id, std::function<void()> aoChegar) {
    const auto alvo = std::ranges::find(m_itens, id, &Item::id);
    if (m_raiz == nullptr || alvo == m_itens.end() || m_correndo) {
      aoChegar();
      return;
    }
    const Item& de = m_itens[m_aberto];
    const float x0 = de.linha->x() + de.no->x(), y0 = de.linha->y() + kFio * m_escala, l0 = de.no->width();
    const float x1 = alvo->linha->x() + alvo->no->x(), y1 = alvo->linha->y() + kFio * m_escala, l1 = alvo->no->width();
    m_correndo = true;
    animacoes.animate(0.0F, 1.0F, static_cast<float>(e::msEntrada), Easing::EaseOutCubic,
                      [this, x0, y0, l0, x1, y1, l1](float t) {
                        if (m_raiz != nullptr) {
                          marcarEm(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, l0 + (l1 - l0) * t);
                        }
                      },
                      std::move(aoChegar), m_raiz);
  }

  void Espacos::soltar() {
    m_itens.clear();
    m_fios.clear();
    m_aberto = 0;
    m_raiz = nullptr;
    m_esquerda = m_direita = m_losango = nullptr;
    m_correndo = false;
  }

} // namespace norvald::faixa
