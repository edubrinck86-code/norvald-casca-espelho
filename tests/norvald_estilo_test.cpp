// Tema claro: prova que o escuro continua cor por cor o de antes e que o claro troca na hora.
#include "shell/norvald/linha_hora.h"
#include "shell/norvald/norvald_estilo.h"
#include "theme/palette_transform.h"

#include <cmath>
#include <cstdio>

namespace e = norvald::estilo;

namespace {

  int falhas = 0;

  bool igual(Color a, Color b) {
    constexpr float tol = 0.5F / 255.0F;
    return std::fabs(a.r - b.r) < tol && std::fabs(a.g - b.g) < tol && std::fabs(a.b - b.b) < tol
        && std::fabs(a.a - b.a) < tol;
  }

  void confere(const char* nome, const ColorSpec& spec, Color esperado) {
    const Color c = resolveColorSpec(spec);
    if (!igual(c, esperado)) {
      std::printf("FALHOU %s: %.3f %.3f %.3f %.3f\n", nome, c.r, c.g, c.b, c.a);
      ++falhas;
    }
  }

  // só os papéis que o estilo lê; os valores são os de palettes/norvald.json (surface já com o surface_tint)
  Palette escura() {
    Palette p{};
    p.primary = e::rgb(0xbfa6bf);
    p.onPrimary = e::rgb(0x24170f);
    p.surface = e::rgb(0x0e1613);
    p.onSurface = e::rgb(0xece3d3);
    p.onSurfaceVariant = e::rgb(0xc3b8a6);
    return p;
  }

  Palette clara() {
    Palette p{};
    p.primary = e::rgb(0x61300f);
    p.onPrimary = e::rgb(0xf1ead9);
    p.surface = e::rgb(0xf1ead9);
    p.onSurface = e::rgb(0x18211b);
    p.onSurfaceVariant = e::rgb(0x2b352e);
    return p;
  }

} // namespace

int main() {
  setPalette(escura());

  // os valores fixos que norvald_estilo.h devolvia antes do tema claro
  confere("tinta", e::tinta(), e::rgb(0xece3d3));
  confere("tinta2", e::tinta2(), e::rgb(0xc3b8a6));
  confere("tinta3", e::tinta3(), e::rgb(0xa69c89));
  confere("linha", e::linha(), e::rgb(0xe2d2ba, 0.11F));
  confere("linhaForte", e::linhaForte(), e::rgb(0xe2d2ba, 0.22F));
  confere("cartao", e::cartao(), e::rgb(0xe2d2ba, 0.09F));
  confere("cartaoHover", e::cartaoHover(), e::rgb(0xe2d2ba, 0.13F));
  confere("quadro", e::quadro(), e::rgb(0xe2d2ba, 0.11F));
  confere("iconeHover", e::iconeHover(), e::rgb(0xe2d2ba, 0.13F));
  confere("navHover", e::navHover(), e::rgb(0xe2d2ba, 0.09F));
  confere("fioCartao", e::fioCartao(), e::rgb(0xe2d2ba, 0.10F));
  confere("sucesso", e::sucesso(), e::rgb(0x3d6b48));
  confere("lareira", e::lareira(), e::rgb(0xe0a15e));
  confere("ambar", e::ambar(), e::rgb(0xe0a15e));
  confere("erro", e::erro(), e::rgb(0xd9826f));
  confere("sobreDestaque", e::sobreDestaque(), e::rgb(0x24170f));
  confere("cobreClaro", e::cobreClaro(), e::corDestaqueClara(0.35F));
  confere("transparente", e::transparente(), clearColor());
  confere("vidro", e::vidro(), e::rgb(0x0e1613, 0.72F));

  // a linha da hora: no escuro, as três cores que eram escritas à mão
  const std::string escuro = e::linhaDaHora("08:00", "ter.");
  for (const char* cor : {"#ece3d3", "#a69c89", "#c3b8a6"}) {
    if (escuro.find(cor) == std::string::npos) {
      std::printf("FALHOU linha da hora (escuro): %s\n", cor);
      ++falhas;
    }
  }

  // os mesmos ColorSpec, já criados no escuro, acompanham a troca (é o que os controles guardam)
  const ColorSpec tinta = e::tinta();
  const ColorSpec tinta3 = e::tinta3();
  const ColorSpec linha = e::linha();
  const ColorSpec cobreClaro = e::cobreClaro();
  const ColorSpec vidro = e::vidro();
  setPalette(clara());
  confere("tinta (claro)", tinta, e::rgb(0x18211b));
  confere("tinta3 (claro)", tinta3, e::rgb(0x353d34));
  confere("linha (claro)", linha, e::rgb(0x3a2c1c, 0.14F));
  confere("cobreClaro (claro)", cobreClaro, e::rgb(0x61300f));
  // bege claro (22/12): o vidro fecha de 0,72 para 0,88; opaco segue opaco
  confere("vidro (claro)", vidro, e::rgb(0xf1ead9, 0.88F));
  if (std::abs(e::corVidro().a - 0.88F) > 0.002F || alfaDoVidroClaro(1.0F) != 1.0F || alfaDoVidroClaro(0.0F) != 0.0F) {
    std::puts("FALHOU alfa do vidro claro");
    ++falhas;
  }
  // no claro a hora e a data saem da tinta do tema (antes ficavam creme sobre papel)
  const std::string claro = e::linhaDaHora("08:00", "ter.");
  for (const char* cor : {"#18211b", "#353d34", "#2b352e"}) {
    if (claro.find(cor) == std::string::npos) {
      std::printf("FALHOU linha da hora (claro): %s\n", cor);
      ++falhas;
    }
  }
  setPalette(escura());
  confere("vidro (volta)", vidro, e::rgb(0x0e1613, 0.72F));
  confere("tinta3 (volta)", tinta3, e::rgb(0xa69c89));
  confere("linha (volta)", linha, e::rgb(0xe2d2ba, 0.11F));

  // o destaque escolhido: no escuro entra como está; no claro escurece até ler sobre o vidro (sobre preto)
  noctalia::theme::GeneratedPalette g;
  g.dark = {{"surface", 0xff0e1613U}, {"primary", 0xffc8834fU}};
  g.light = {{"surface", 0xfff1ead9U}, {"primary", 0xff61300fU}};
  noctalia::theme::applyAccent(g, "#bfa6bf,#e1d6e1");
  const Color fundo = lerpColor(e::rgb(0x000000), e::rgb(0xf1ead9), 0.88F);
  for (const char* papel : {"primary", "secondary"}) {
    const Color c = e::rgb(g.light[papel] & 0xffffffU);
    const float razao = (relativeLuminance(fundo) + 0.05F) / (relativeLuminance(c) + 0.05F);
    if (razao < 4.45F) {
      std::printf("FALHOU contraste %s: %.2f\n", papel, razao);
      ++falhas;
    }
  }
  if (g.dark["primary"] != 0xffbfa6bfU || g.dark["secondary"] != 0xffe1d6e1U || g.light["on_primary"] != 0xfff1ead9U) {
    std::puts("FALHOU destaque");
    ++falhas;
  }

  if (falhas == 0) {
    std::puts("norvald_estilo: ok");
  }
  return falhas == 0 ? 0 : 1;
}
