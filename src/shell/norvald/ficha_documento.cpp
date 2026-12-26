#include "shell/norvald/ficha_documento.h"

#include "render/core/render_styles.h"
#include "render/scene/node.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/miniaturas.h"
#include "shell/norvald/prateleira_lista.h"
#include "ui/controls/image.h"
#include "ui/builders.h"
#include "ui/controls/box.h"
#include "ui/controls/glyph.h"
#include "ui/controls/label.h"

namespace e = norvald::estilo;

namespace {

  Color cobreDaSelecao() { return norvald::estilo::corDestaque(); }

  // --h do protótipo, pela extensão
  Color luzDoTipo(const std::string& ext, bool pasta) {
    if (pasta) return cobreDaSelecao();
    if (ext == "PDF") return e::rgb(0xe07a5f);
    if (ext == "XLSX" || ext == "XLS" || ext == "ODS" || ext == "CSV") return e::rgb(0xb9c96f);
    if (ext == "MD" || ext == "TXT") return e::rgb(0x7fb3a6);
    if (ext == "DOCX" || ext == "DOC" || ext == "ODT") return e::rgb(0x8aa6c9);
    return e::rgb(0x9aa89e);
  }

  // v4 (21/12): seleção e pasta acesas em cobre, não mais no verde do papel de parede

  Color comAlfa(Color c, float a) {
    c.a = a;
    return c;
  }

} // namespace

namespace norvald {

  std::unique_ptr<Node> fichaDocumento(const std::filesystem::path& arquivo, bool pasta, float escala, float tamanho,
                                       bool selecionada) {
    const float k = escala * tamanho;
    const float w = 54.0F * k;
    const float h = 66.0F * k;
    auto [ext, cor] = fichaDe(arquivo);
    (void)cor;
    if (ext == "XLSX") ext = "XLS";
    const Color luz = luzDoTipo(ext, pasta);
    const float dobra = 15.0F * k;
    // 14/12, ele: "a borda está em todos" (passava por cima da orelha). O canto de cima à direita é côncavo:
    // a folha perde um quarto de círculo e a borda segue a curva; a orelha clara deita por cima, a partir da dobra.
    const Radii raio(8 * k, dobra, 8 * k, 8 * k);
    CornerShapes cantos;
    cantos.tr = CornerShape::Concave;

    auto raiz = ui::node({.width = w, .height = h});

    // 14/12, ele: "as pastas estão meio esquisitas" (era a folha com uma pasta desenhada dentro). Pasta tem forma
    // de pasta: aba em cima à esquerda e corpo mais largo que alto, no mesmo vidro escuro, com a luz musgo embaixo.
    // 22/12 (ele): a seleção da pasta era um anel que contornava só o corpo (a aba ficava de fora). Agora a pasta
    // inteira acende: brilho atrás das duas partes, aba e corpo puxados para o cobre, sem anel.
    if (pasta) {
      const float pw = 60.0F * k;
      const float ph = 46.0F * k;
      const float px = (w - pw) / 2.0F;
      const float py = (h - ph) / 2.0F + 4.0F * k;
      const float aba = 8.0F * k;
      const auto vidroEscuro = [](float alfaLuz, Color l, Radii r) {
        return RoundedRectStyle{.border = rgba(1.0F, 1.0F, 1.0F, 0.0F), // 22/12: sem fio; a forma é a própria cor
                                .fillMode = FillMode::LinearGradient,
                                .gradientDirection = GradientDirection::Vertical,
                                .gradientStops = {{{.position = 0.0F, .color = e::porModoCor(e::rgb(0x323a34), e::rgb(0xd8bf95))},
                                                   {.position = 0.45F, .color = e::porModoCor(e::rgb(0x1c221e), e::rgb(0xc9ab7c))},
                                                   {.position = 0.80F, .color = lerpColor(e::porModoCor(e::rgb(0x121614), e::rgb(0xbd9d6c)), l, alfaLuz * 0.5F)},
                                                   {.position = 1.0F, .color = lerpColor(e::porModoCor(e::rgb(0x0c0e0d), e::rgb(0xb08f5e)), l, alfaLuz)}}},
                                .radius = r,
                                .borderWidth = 1.0F};
      };
      if (selecionada) {
        raiz->addChild(ui::box({.width = pw + 8 * k, .height = ph + aba + 8 * k, .configure = [=](Box& b) {
                                  b.setPosition(px - 4 * k, py - aba - 4 * k);
                                  b.setStyle(RoundedRectStyle{.fill = comAlfa(cobreDaSelecao(), 0.42F),
                                                              .radius = Radii(10 * k), .softness = 12 * k});
                                }}));
      }
      // aba
      raiz->addChild(ui::box({.width = pw * 0.42F, .height = aba + 6 * k, .configure = [=](Box& b) {
                                b.setPosition(px, py - aba);
                                b.setStyle(RoundedRectStyle{.fill = selecionada ? lerpColor(e::porModoCor(e::rgb(0x2a312c), e::rgb(0xc4a372)), cobreDaSelecao(), 0.45F)
                                                                            : e::porModoCor(e::rgb(0x2a312c), e::rgb(0xc4a372)),
                                                            .border = rgba(1.0F, 1.0F, 1.0F, 0.0F), // 22/12: sem fio; a forma é a própria cor
                                                            .radius = Radii(5 * k, 5 * k, 0.0F, 0.0F),
                                                            .borderWidth = 1.0F});
                              }}));
      // corpo
      raiz->addChild(ui::box({.width = pw, .height = ph, .configure = [=](Box& b) {
                                b.setPosition(px, py);
                                b.setStyle(vidroEscuro(selecionada ? 0.95F : 0.55F, luz, Radii(3 * k, 8 * k, 8 * k, 8 * k)));
                              }}));
      return raiz;
    }

    // .a-arq.sel .ficha: anel musgo de 2 px e brilho em volta
    if (selecionada) {
      raiz->addChild(ui::box({.width = w + 8 * k, .height = h + 8 * k, .configure = [k, luz](Box& b) {
                                b.setPosition(-4 * k, -4 * k);
                                b.setStyle(RoundedRectStyle{.fill = comAlfa(cobreDaSelecao(), 0.30F),
                                                            .radius = Radii(12 * k, 20 * k, 12 * k, 12 * k),
                                                            .softness = 10 * k});
                                (void)luz;
                              }}));
      raiz->addChild(ui::box({.width = w + 4 * k, .height = h + 4 * k, .configure = [k](Box& b) {
                                b.setPosition(-2 * k, -2 * k);
                                b.setStyle(RoundedRectStyle{.fill = rgba(0.0F, 0.0F, 0.0F, 0.0F), .border = cobreDaSelecao(),
                                                            .radius = Radii(10 * k, 18 * k, 10 * k, 10 * k),
                                                            .borderWidth = 2 * k});
                              }}));
    }
    // folha: linear-gradient(165deg,#2c312d,#0c0e0d), borda clara de 1 px
    raiz->addChild(ui::box({.width = w, .height = h, .configure = [raio, cantos](Box& b) {
                              b.setStyle(RoundedRectStyle{
                                  .border = e::porModoCor(rgba(1.0F, 1.0F, 1.0F, 0.12F), e::rgb(e::kLinhaClara, 0.28F)),
                                  .fillMode = FillMode::LinearGradient,
                                  .gradientDirection = GradientDirection::Vertical,
                                  .gradientStops = {{{.position = 0.0F, .color = e::porModoCor(e::rgb(0x2c312d), e::rgb(0xfbf6ea))},
                                                     {.position = 0.5F, .color = e::porModoCor(e::rgb(0x1a1e1b), e::rgb(0xf4eddc))},
                                                     {.position = 0.9F, .color = e::porModoCor(e::rgb(0x0e100f), e::rgb(0xeae0ca))},
                                                     {.position = 1.0F, .color = e::porModoCor(e::rgb(0x0c0e0d), e::rgb(0xe6dbc2))}}},
                                  .corners = cantos,
                                  .radius = raio,
                                  .borderWidth = 1.0F});
                            }}));
    // a luz do tipo, de baixo para cima, sumindo antes do meio
    raiz->addChild(ui::box({.width = w, .height = h, .configure = [raio, luz, cantos](Box& b) {
                              b.setStyle(RoundedRectStyle{
                                  .fillMode = FillMode::LinearGradient,
                                  .gradientDirection = GradientDirection::Vertical,
                                  .gradientStops = {{{.position = 0.0F, .color = comAlfa(luz, 0.0F)},
                                                     {.position = 0.45F, .color = comAlfa(luz, 0.0F)},
                                                     {.position = 0.85F, .color = comAlfa(luz, 0.38F)},
                                                     {.position = 1.0F, .color = comAlfa(luz, 0.62F)}}},
                                  .corners = cantos,
                                  .radius = raio});
                            }}));
    {
      // a orelha: quarto de círculo claro, da dobra para baixo e para a esquerda, com borda própria
      raiz->addChild(ui::box({.width = dobra, .height = dobra, .configure = [w, dobra, k](Box& b) {
                                b.setPosition(w - dobra, 0.0F);
                                b.setStyle(RoundedRectStyle{
                                    .border = e::porModoCor(rgba(1.0F, 1.0F, 1.0F, 0.22F), e::rgb(e::kLinhaClara, 0.28F)),
                                    .fillMode = FillMode::LinearGradient,
                                    .gradientDirection = GradientDirection::Vertical,
                                    .gradientStops = {{{.position = 0.0F, .color = e::porModoCor(e::rgb(0x6a726c), e::rgb(0xfbf6ea))},
                                                       {.position = 0.5F, .color = e::porModoCor(e::rgb(0x4c544e), e::rgb(0xddd1b8))},
                                                       {.position = 1.0F, .color = e::porModoCor(e::rgb(0x353c37), e::rgb(0xcabc9e))},
                                                       {.position = 1.0F, .color = e::porModoCor(e::rgb(0x353c37), e::rgb(0xcabc9e))}}},
                                    .radius = Radii(0.0F, dobra, 0.0F, 3 * k),
                                    .borderWidth = 1.0F});
                              }}));
      // linhas de texto: 4 traços de 1,5 px a cada 6
      for (int i = 0; i < 4; ++i) {
        raiz->addChild(ui::box({.width = w - 24 * k, .height = 1.5F * k, .configure = [k, i](Box& b) {
                                  b.setPosition(12 * k, 16 * k + static_cast<float>(i) * 6 * k);
                                  b.setFill(e::porModo(rgba(1.0F, 1.0F, 1.0F, 0.16F), e::rgb(e::kLinhaClara, 0.22F)));
                                }}));
      }
    }
    // a sigla, branca, embaixo e centralizada (numa linha da largura da folha; o rótulo sozinho ia para a esquerda)
    {
      const std::string sigla = ext;
      auto linha = ui::row({.align = FlexAlign::Center, .justify = FlexJustify::Center, .width = w,
                            .height = 14 * k, .configure = [h, k](Flex& f) { f.setPosition(0.0F, h - 9 * k - 14 * k); }});
      linha->addChild(ui::label({.text = sigla, .fontSize = 11.5F * k, .fontWeight = FontWeight::Bold,
                                 .color = e::porModo(rgba(1.0F, 1.0F, 1.0F, 1.0F), e::rgb(0x18211b))}));
      raiz->addChild(std::move(linha));
    }
    return raiz;
  }

  std::unique_ptr<Node> fichaComMiniatura(const std::filesystem::path& arquivo, bool pasta, float escala,
                                          float tamanho, bool selecionada, Renderer& renderer,
                                          std::function<void()> aoFicar, int lado) {
    if (pasta || Miniaturas::tipoDe(arquivo) == Miniaturas::Tipo::Nenhuma) {
      return fichaDocumento(arquivo, pasta, escala, tamanho, selecionada);
    }
    const auto pronta = Miniaturas::pronta(arquivo, lado);
    if (!pronta.has_value()) {
      Miniaturas::pedir(arquivo, lado, std::move(aoFicar));
      return fichaDocumento(arquivo, pasta, escala, tamanho, selecionada);
    }
    // a página: mesmo tamanho da ficha (54×66 × k), recortada para cobrir, canto 6, fio claro; a sigla numa
    // etiqueta da cor do tipo embaixo, para o tipo continuar legível sem abrir
    const float k = escala * tamanho;
    const float w = 54.0F * k;
    const float h = 66.0F * k;
    auto [ext, cor] = fichaDe(arquivo);
    (void)cor;
    const Color luz = luzDoTipo(ext, false);
    auto raiz = ui::node({.width = w, .height = h});
    raiz->addChild(ui::box({.width = w, .height = h, .configure = [k](Box& b) {
                              b.setStyle(RoundedRectStyle{.fill = e::rgb(0xf3efe2), .radius = Radii(6 * k)});
                            }}));
    raiz->addChild(ui::image({.fit = ImageFit::Cover, .radius = 6 * k, .width = w, .height = h,
                              .configure = [&renderer, caminho = pronta->string(), k, selecionada](Image& img) {
                                img.setSourceFile(renderer, caminho);
                                img.setBorder(selecionada ? cobreDaSelecao()
                                                          : e::porModoCor(rgba(1.0F, 1.0F, 1.0F, 0.14F), e::rgb(e::kLinhaClara, 0.28F)),
                                              selecionada ? 2 * k : 1.0F);
                              }}));
    if (Miniaturas::tipoDe(arquivo) == Miniaturas::Tipo::Pdf) {
      auto etiqueta = ui::row({.align = FlexAlign::Center, .paddingH = 4 * k, .fill = fixedColorSpec(comAlfa(luz, 0.92F)),
                               .radius = 3 * k, .height = 12 * k, .configure = [k, h](Flex& f) {
                                 f.setPosition(4 * k, h - 16 * k);
                               }});
      etiqueta->addChild(ui::label({.text = ext, .fontSize = 8.5F * k, .fontWeight = FontWeight::Bold,
                                    .color = fixedColorSpec(rgba(1.0F, 1.0F, 1.0F, 1.0F))}));
      raiz->addChild(std::move(etiqueta));
    }
    return raiz;
  }

} // namespace norvald
