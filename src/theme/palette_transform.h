#pragma once

#include "theme/fixed_palette.h"

namespace noctalia::theme {

  // Re-anchors the dark surface ramp to true black: every surface-family token is
  // lowered by the tone of `surface`, so the background lands on tone 0 and the
  // elevation ladder keeps its relative steps, hue and chroma. Text, accents and
  // outlines are left alone, so contrast against the surfaces is preserved.
  //
  // Only the dark token map is touched — banding on OLED panels is a dark-background
  // problem, and a light palette has no true-black base to anchor to.
  void applyPureBlackDark(TokenMap& darkTokens);
  void applyPureBlackDark(GeneratedPalette& palette);

  // Norvald OS: re-tints the dark surface ramp to a fixed colour (#RRGGBB). `surface` lands
  // exactly on the tint; the other steps keep their tone distance to it, so the elevation
  // ladder survives. Returns false (and changes nothing) when the hex is not valid.
  bool applySurfaceTint(TokenMap& darkTokens, std::string_view hex);
  bool applySurfaceTint(GeneratedPalette& palette, std::string_view hex);

  // Norvald OS (15/12/2026): the accent the person picks in Configurações › Papel de parede e estilo
  // ("#RRGGBB" or "#RRGGBB,#RRGGBB"): primary and secondary of the dark map. Applied after the
  // surface tint, so the glass stays fixed and only the accent changes. False when the hex is invalid.
  bool applyAccent(TokenMap& darkTokens, std::string_view spec);
  // Norvald OS: o mesmo destaque no lado claro, escurecido até ter contraste; on_primary vira a cor do papel.
  void applyLightAccent(TokenMap& lightTokens, std::string_view spec);
  bool applyAccent(GeneratedPalette& palette, std::string_view spec);

  void applyHighContrast(TokenMap& tokens, bool isDark);
  void applyHighContrast(GeneratedPalette& palette);

} // namespace noctalia::theme
