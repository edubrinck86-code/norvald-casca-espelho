#include "shell/norvald/agenda_cor.h"

#include <charconv>
#include <cmath>
#include <cstdint>

namespace norvald::agenda {

  namespace {
    double linear(float c) noexcept {
      return c <= 0.04045F ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4);
    }
    double luminancia(Color c) noexcept {
      return 0.2126 * linear(c.r) + 0.7152 * linear(c.g) + 0.0722 * linear(c.b);
    }
    Color misturar(Color a, Color b, float t) noexcept {
      return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, a.a};
    }
  } // namespace

  Color corDaAgenda(std::string_view hex, Color reserva) noexcept {
    if (hex.size() < 7 || hex[0] != '#') {
      return reserva;
    }
    std::uint32_t v = 0;
    const auto r = std::from_chars(hex.data() + 1, hex.data() + 7, v, 16);
    if (r.ec != std::errc{} || r.ptr != hex.data() + 7) {
      return reserva;
    }
    return {
        static_cast<float>((v >> 16) & 0xFF) / 255.0F, static_cast<float>((v >> 8) & 0xFF) / 255.0F,
        static_cast<float>(v & 0xFF) / 255.0F, 1.0F
    };
  }

  double contraste(Color a, Color b) noexcept {
    const double la = luminancia(a) + 0.05;
    const double lb = luminancia(b) + 0.05;
    return la > lb ? la / lb : lb / la;
  }

  Color comContraste(Color cor, Color fundo, double minimo) noexcept {
    const bool fundoEscuro = luminancia(fundo) < 0.18;
    const Color alvo = fundoEscuro ? Color{1, 1, 1, 1} : Color{0, 0, 0, 1};
    Color c = cor;
    for (int i = 1; i <= 20 && contraste(c, fundo) < minimo; ++i) {
      c = misturar(cor, alvo, static_cast<float>(i) * 0.05F);
    }
    return c;
  }

  Color tintaSobre(Color cor, Color clara, Color escura) noexcept {
    return contraste(cor, clara) >= contraste(cor, escura) ? clara : escura;
  }

} // namespace norvald::agenda
