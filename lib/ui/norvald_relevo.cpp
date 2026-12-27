#include "ui/norvald_relevo.h"

#include "ui/controls/flex.h"

#include <algorithm>

namespace norvald::relevo {

  namespace {
    int g_escopos = 0; // só a linha da interface monta telas

    // lighten negativo escurece o papel do tema (palette.cpp)
    ColorSpec tom(ColorRole papel, float noEscuro, float noClaro, float alfa = 1.0F) noexcept {
      ColorSpec c = colorSpecFromRole(papel, alfa);
      c.lighten = noEscuro;
      c.lightenOnLight = noClaro;
      return c;
    }

    void relevar(RoundedRectStyle& s, ReliefMode modo, float tamanho) {
      s.relief.mode = modo;
      s.relief.light = luz();
      s.relief.shadow = sombra();
      s.relief.size = tamanho;
      // peça que some (animação do passar do mouse) leva a sombra junto
      s.relief.light.a *= s.fill.a;
      s.relief.shadow.a *= s.fill.a;
    }
  } // namespace

  ColorSpec bandeja() noexcept {
    return colorSpecFromRole(ColorRole::Surface, isLightPalette() ? 0.97F : 0.93F);
  }
  ColorSpec pedra() noexcept { return tom(ColorRole::Surface, 0.051F, -0.03F); }
  ColorSpec poco() noexcept { return tom(ColorRole::SurfaceContainer, -0.10F, -0.025F); }
  ColorSpec tecla() noexcept { return tom(ColorRole::Surface, 0.057F, -0.03F); }
  ColorSpec teclaAlta() noexcept { return tom(ColorRole::Surface, 0.082F, 0.02F); }
  ColorSpec vazia() noexcept { return tom(ColorRole::Surface, 0.010F, -0.09F); }

  // a sombra do claro é marrom, nunca cinza
  Color luz() noexcept {
    return isLightPalette() ? rgba(1.0F, 0.988F, 0.953F, 0.95F) : rgba(0.588F, 0.722F, 0.639F, 0.13F);
  }
  Color sombra() noexcept {
    return isLightPalette() ? rgba(0.439F, 0.337F, 0.196F, 0.36F) : rgba(0.0F, 0.0F, 0.0F, 0.50F);
  }

  void subir(RoundedRectStyle& s, float tamanho) { relevar(s, ReliefMode::Raised, tamanho); }
  void afundar(RoundedRectStyle& s, float tamanho) { relevar(s, ReliefMode::Sunken, tamanho); }

  void degrade(RoundedRectStyle& s, float forca) {
    const Color c = s.fill;
    const auto vezes = [&](float k) {
      return rgba(std::min(1.0F, c.r * k), std::min(1.0F, c.g * k), std::min(1.0F, c.b * k), c.a);
    };
    s.fillMode = FillMode::LinearGradient;
    s.gradientDirection = GradientDirection::Vertical;
    s.gradientStops = {{{.position = 0.0F, .color = vezes(1.0F + forca)},
                        {.position = 1.0F, .color = vezes(1.0F - forca)},
                        {.position = 1.0F, .color = vezes(1.0F - forca)},
                        {.position = 1.0F, .color = vezes(1.0F - forca)}}};
  }

  void degradeDeTecla(RoundedRectStyle& s) { degrade(s, isLightPalette() ? 0.034F : 0.14F); }
  void degradeDeCobre(RoundedRectStyle& s) { degrade(s, 0.11F); }

  void pedra(Flex& f, float raio) {
    f.setFill(pedra());
    f.clearBorder();
    f.setRadius(raio);
    f.setBackgroundFinish([](RoundedRectStyle& s) { subir(s); });
  }

  void poco(Flex& f, float raio, float tamanho) {
    f.setFill(poco());
    f.clearBorder();
    f.setRadius(raio);
    f.setBackgroundFinish([tamanho](RoundedRectStyle& s) { afundar(s, tamanho); });
  }

  void tecla(Flex& f, float raio, float tamanho) {
    f.setFill(tecla());
    f.clearBorder();
    f.setRadius(raio);
    f.setBackgroundFinish([tamanho](RoundedRectStyle& s) {
      subir(s, tamanho);
      degradeDeTecla(s);
    });
  }

  Escopo::Escopo() noexcept { ++g_escopos; }
  Escopo::~Escopo() { --g_escopos; }
  bool ativo() noexcept { return g_escopos > 0; }

} // namespace norvald::relevo
