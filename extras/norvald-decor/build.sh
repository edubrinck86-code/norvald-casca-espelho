#!/bin/sh
# Norvald OS (22/12/2026): o plugin de decoração com os botões da casca, compilado contra o wayfire-dev 0.9 do Debian
# -Bsymbolic: o libdecoration original tem as mesmas classes (wf::decor::*); sem isto, as chamadas resolviam
# para o desenho dele quando os dois estavam na memória (22/12, as bolinhas cinzas voltaram no 1º teste ao vivo)
set -e
cd "$(dirname "$0")"
g++ -std=c++17 -O2 -fPIC -shared -DWLR_USE_UNSTABLE -DWAYFIRE_PLUGIN -I. $(pkg-config --cflags wayfire wlroots-0.18 cairo pango pangocairo wf-config) \
  decoration.cpp deco-subsurface.cpp deco-button.cpp deco-layout.cpp deco-theme.cpp \
  $(pkg-config --libs cairo pango pangocairo wf-config) -Wl,-Bsymbolic -o libnorvald-decor.so
