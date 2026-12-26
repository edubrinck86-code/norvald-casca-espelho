#include "shell/norvald/relevo.h"

#include "shell/norvald/norvald_estilo.h"
#include "ui/builders.h"
#include "ui/controls/box.h"
#include "ui/controls/flex.h"

#include <algorithm>
#include <utility>

namespace e = norvald::estilo;

namespace norvald::relevo {

  namespace {
    // tom de cima e de baixo da mesma peça: 145° no protótipo, aqui de cima para baixo
    void degrade(RoundedRectStyle& s, float forca) {
      const Color c = s.fill;
      const auto tom = [&](float k) {
        return rgba(std::min(1.0F, c.r * k), std::min(1.0F, c.g * k), std::min(1.0F, c.b * k), c.a);
      };
      s.fillMode = FillMode::LinearGradient;
      s.gradientDirection = GradientDirection::Vertical;
      s.gradientStops = {{{.position = 0.0F, .color = tom(1.0F + forca)},
                          {.position = 1.0F, .color = tom(1.0F - forca)},
                          {.position = 1.0F, .color = tom(1.0F - forca)},
                          {.position = 1.0F, .color = tom(1.0F - forca)}}};
    }

    float forcaDaTecla() { return e::claro() ? 0.034F : 0.14F; }

    void relevar(RoundedRectStyle& s, ReliefMode modo, float tamanho) {
      s.relief.mode = modo;
      s.relief.light = luz();
      s.relief.shadow = sombra();
      s.relief.size = tamanho;
    }
  } // namespace

  ColorSpec bandeja() noexcept { return e::porModo(e::rgb(0x101814, 0.93F), e::rgb(0xece3d0, 0.97F)); }
  ColorSpec pedra() noexcept { return e::porModo(e::rgb(0x1b2621), e::rgb(0xece3cf)); }
  ColorSpec poco() noexcept { return e::porModo(e::rgb(0x151e1a), e::rgb(0xdfd4bc)); }
  ColorSpec tecla() noexcept { return e::porModo(e::rgb(0x1c2822), e::rgb(0xece4d0)); }
  ColorSpec teclaHover() noexcept { return e::porModo(e::rgb(0x212f28), e::rgb(0xf3ecdb)); }
  // a sombra do claro é marrom, nunca cinza
  Color luz() noexcept { return e::porModoCor(e::rgb(0x96b8a3, 0.13F), e::rgb(0xfffcf3, 0.95F)); }
  Color sombra() noexcept { return e::porModoCor(e::rgb(0x000000, 0.50F), e::rgb(0x705632, 0.36F)); }

  ColorSpec corDoAviso(TomDoAviso tom) noexcept {
    switch (tom) {
    case TomDoAviso::Urgente: return e::porModo(e::rgb(0xe0604a), e::rgb(0xc8402a));
    case TomDoAviso::Zap: return e::porModo(e::rgb(0x58b474), e::rgb(0x2c9a52));
    case TomDoAviso::Comum: break;
    }
    return e::porModo(e::rgb(0xc8834f), e::rgb(0xd07a35));
  }

  Retoque alto(float tamanho) {
    return [tamanho](RoundedRectStyle& s) { relevar(s, ReliefMode::Raised, tamanho); };
  }

  Retoque fundo(float tamanho) {
    return [tamanho](RoundedRectStyle& s) { relevar(s, ReliefMode::Sunken, tamanho); };
  }

  // No claro o papel come o brilho: a mesma força do escuro some na sombra marrom.
  Retoque brilho(TomDoAviso tom, bool aceso, float alcance) {
    return [tom, aceso, alcance](RoundedRectStyle& s) {
      Color c = resolveColorSpec(corDoAviso(tom));
      c.a = e::claro() ? 0.48F : 0.34F;
      s.relief.glow = c;
      s.relief.glowBlur = aceso ? alcance : 0.0F;
      if (aceso && s.relief.mode == ReliefMode::Raised) {
        c.a = e::claro() ? 0.50F : 0.42F;
        s.relief.shadow = c;
      }
    };
  }

  Retoque juntar(Retoque a, Retoque b) {
    return [a = std::move(a), b = std::move(b)](RoundedRectStyle& s) {
      a(s);
      b(s);
    };
  }

  std::unique_ptr<Box> corpo(float raio) {
    auto c = ui::box({.fill = bandeja(), .border = e::aro(), .borderWidth = 1.0F, .radius = raio});
    c->setParticipatesInLayout(false);
    c->setHitTestVisible(false);
    return c;
  }

  void pedra(Flex& f, float raio) {
    f.setFill(pedra());
    f.setRadius(raio);
    f.setBackgroundFinish(alto());
  }

  void poco(Flex& f, float raio, float tamanho) {
    f.setFill(poco());
    f.setRadius(raio);
    f.setBackgroundFinish(fundo(tamanho));
  }

  Button::ButtonPalette paletaTecla(bool principal) {
    Button::ButtonPalette p;
    const auto borda = e::transparente();
    if (principal) {
      p.normal = {.bg = e::cobre(), .border = borda, .label = e::sobreDestaque()};
      p.hover = {.bg = e::cobreClaro(), .border = borda, .label = e::sobreDestaque()};
      p.pressed = {.bg = fixedColorSpec(e::corDestaqueEscura(0.18F)), .border = borda, .label = e::sobreDestaque()};
    } else {
      p.normal = {.bg = tecla(), .border = borda, .label = e::tinta()};
      p.hover = {.bg = teclaHover(), .border = borda, .label = e::tinta()};
      p.pressed = {.bg = poco(), .border = borda, .label = e::tinta()};
    }
    p.disabled = {.bg = pedra(), .border = borda, .label = e::tinta3()};
    return p;
  }

  void tecla(Button& b, bool principal, float tamanho) {
    b.setCustomPalette(paletaTecla(principal));
    b.setBackgroundFinish([&b, principal, tamanho](RoundedRectStyle& s) {
      if (!b.enabled()) {
        s.relief = {};
        return;
      }
      const bool afundada = b.pressed() || b.selected();
      relevar(s, afundada ? ReliefMode::Sunken : ReliefMode::Raised, tamanho);
      if (!afundada) {
        degrade(s, principal ? 0.11F : forcaDaTecla());
      }
    });
  }

} // namespace norvald::relevo
