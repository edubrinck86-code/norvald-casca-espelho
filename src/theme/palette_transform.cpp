#include "theme/palette_transform.h"

#include "cpp/cam/hct.h"
#include "cpp/utils/utils.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace noctalia::theme {

  namespace {

    namespace mcu = material_color_utilities;

    // The dark elevation ladder, plus the two terminal tokens that are the background
    // itself. terminal_selection_bg and terminal_normal_black are deliberately absent:
    // a terminal needs them to stay visible against the background, not to follow it.
    constexpr std::array<std::string_view, 12> kSurfaceRamp = {{
        "background",
        "surface",
        "surface_variant",
        "surface_dim",
        "surface_bright",
        "surface_container_lowest",
        "surface_container_low",
        "surface_container",
        "surface_container_high",
        "surface_container_highest",
        "terminal_background",
        "terminal_cursor_text",
    }};

    std::uint32_t lowerTone(std::uint32_t argb, double shift) {
      mcu::Hct hct(argb);
      hct.set_tone(std::max(0.0, hct.get_tone() - shift));
      return hct.ToInt();
    }

    // contraste WCAG entre duas cores ARGB
    double contraste(std::uint32_t a, std::uint32_t b) {
      const double ya = mcu::YFromLstar(mcu::LstarFromArgb(a));
      const double yb = mcu::YFromLstar(mcu::LstarFromArgb(b));
      return (std::max(ya, yb) + 5.0) / (std::min(ya, yb) + 5.0);
    }

    // fundo de referência do claro: o vidro a 0,72 sobre um papel de parede de tom médio (0,72 + 0,28 * 0,57 = 0,88)
    std::uint32_t vidroSobreTomMedio(std::uint32_t argb) {
      std::uint32_t out = 0xFF000000U;
      for (const int shift : {16, 8, 0}) {
        out |= static_cast<std::uint32_t>(((argb >> shift) & 0xFFU) * 0.88) << shift;
      }
      return out;
    }

    // mesma matiz, escurecida até 4,5:1 contra o fundo
    std::uint32_t escurecerAte(std::uint32_t cor, std::uint32_t fundo) {
      mcu::Hct hct(cor);
      while (hct.get_tone() > 0.0 && contraste(hct.ToInt(), fundo) < 4.5) {
        hct.set_tone(std::max(0.0, hct.get_tone() - 1.0));
      }
      return hct.ToInt();
    }

    std::optional<std::uint32_t> lerHex(std::string_view hex) {
      while (!hex.empty() && hex.front() == ' ') {
        hex.remove_prefix(1);
      }
      while (!hex.empty() && hex.back() == ' ') {
        hex.remove_suffix(1);
      }
      if (!hex.empty() && hex.front() == '#') {
        hex.remove_prefix(1);
      }
      if (hex.size() != 6) {
        return std::nullopt;
      }
      std::uint32_t rgb = 0;
      for (const char c : hex) {
        const int d = (c >= '0' && c <= '9') ? c - '0'
                      : (c >= 'a' && c <= 'f') ? c - 'a' + 10
                      : (c >= 'A' && c <= 'F') ? c - 'A' + 10
                                               : -1;
        if (d < 0) {
          return std::nullopt;
        }
        rgb = (rgb << 4) | static_cast<std::uint32_t>(d);
      }
      return 0xFF000000U | rgb;
    }

  } // namespace

  void applyPureBlackDark(TokenMap& darkTokens) {
    const auto base = darkTokens.find("surface");
    if (base == darkTokens.end()) {
      return;
    }
    // Shifting by the base tone puts `surface` on tone 0 and drops everything above it
    // by the same amount; tokens already below the base clamp to black.
    const double shift = mcu::Hct(base->second).get_tone();
    if (shift <= 0.0) {
      return;
    }
    for (const std::string_view key : kSurfaceRamp) {
      if (const auto it = darkTokens.find(std::string(key)); it != darkTokens.end()) {
        it->second = lowerTone(it->second, shift);
      }
    }
  }

  void applyPureBlackDark(GeneratedPalette& palette) {
    if (!palette.dark.empty()) {
      applyPureBlackDark(palette.dark);
    }
  }

  bool applySurfaceTint(TokenMap& darkTokens, std::string_view hex) {
    const auto lido = lerHex(hex);
    if (!lido) {
      return false;
    }
    const std::uint32_t rgb = *lido & 0xFFFFFFU;
    const auto base = darkTokens.find("surface");
    if (base == darkTokens.end()) {
      return false;
    }
    const mcu::Hct tint(0xFF000000U | rgb);
    const double shift = tint.get_tone() - mcu::Hct(base->second).get_tone();
    for (const std::string_view key : kSurfaceRamp) {
      if (const auto it = darkTokens.find(std::string(key)); it != darkTokens.end()) {
        if (key == "surface") {
          it->second = 0xFF000000U | rgb;
          continue;
        }
        const double tone = std::clamp(mcu::Hct(it->second).get_tone() + shift, 0.0, 100.0);
        it->second = mcu::Hct(tint.get_hue(), tint.get_chroma(), tone).ToInt();
      }
    }
    return true;
  }

  bool applySurfaceTint(GeneratedPalette& palette, std::string_view hex) {
    return !palette.dark.empty() && applySurfaceTint(palette.dark, hex);
  }

  void applyLightAccent(TokenMap& lightTokens, std::string_view spec) {
    const auto surface = lightTokens.find("surface");
    if (surface == lightTokens.end() || mcu::LstarFromArgb(surface->second) < 50.0) {
      return; // paleta sem lado claro (light = dark): o destaque do escuro já serve
    }
    const std::uint32_t papel = surface->second;
    const std::uint32_t fundo = vidroSobreTomMedio(papel);
    TokenMap escolhido;
    if (!applyAccent(escolhido, spec)) {
      return;
    }
    lightTokens["primary"] = escurecerAte(escolhido["primary"], fundo);
    lightTokens["secondary"] = escurecerAte(escolhido["secondary"], fundo);
    lightTokens["on_primary"] = papel;
    lightTokens["on_secondary"] = papel;
    if (lightTokens.contains("surface_tint")) {
      lightTokens["surface_tint"] = lightTokens["primary"];
    }
  }

  bool applyAccent(TokenMap& darkTokens, std::string_view spec) {
    const auto virgula = spec.find(',');
    const auto principal = lerHex(spec.substr(0, virgula));
    if (!principal) {
      return false;
    }
    std::uint32_t segunda = 0;
    if (virgula != std::string_view::npos) {
      const auto lida = lerHex(spec.substr(virgula + 1));
      if (!lida) {
        return false;
      }
      segunda = *lida;
    } else {
      // sem a segunda cor, a clara sai da mesma matiz em tom 88 (o --musgo2 do protótipo fica perto disso)
      mcu::Hct hct(*principal);
      hct.set_tone(88.0);
      segunda = hct.ToInt();
    }
    darkTokens["primary"] = *principal;
    darkTokens["secondary"] = segunda;
    if (darkTokens.contains("surface_tint")) {
      darkTokens["surface_tint"] = *principal;
    }
    return true;
  }

  bool applyAccent(GeneratedPalette& palette, std::string_view spec) {
    if (palette.dark.empty() || !applyAccent(palette.dark, spec)) {
      return false;
    }
    applyLightAccent(palette.light, spec);
    return true;
  }

  void applyHighContrast(TokenMap& tokens, bool isDark) {
    for (auto& [key, value] : tokens) {
      mcu::Hct hct(value);
      double tone = hct.get_tone();

      if (key == "outline" || key == "outline_variant") {
        // Force borders to be highly visible: extremely light in dark mode, extremely dark in light mode
        tone = isDark ? std::max(tone, 80.0) : std::min(tone, 20.0);
      } else {
        // Aggressive contrast stretch for everything else:
        // Push darks darker and lights lighter to separate backgrounds from foregrounds
        if (tone < 50.0) {
          tone = std::max(0.0, tone - 20.0);
        } else {
          tone = std::min(100.0, tone + 20.0);
        }
      }

      hct.set_tone(tone);
      value = hct.ToInt();
    }
  }

  void applyHighContrast(GeneratedPalette& palette) {
    if (!palette.dark.empty()) {
      applyHighContrast(palette.dark, true);
    }
    if (!palette.light.empty()) {
      applyHighContrast(palette.light, false);
    }
  }

} // namespace noctalia::theme
