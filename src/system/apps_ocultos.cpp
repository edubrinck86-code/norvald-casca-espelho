#include "system/apps_ocultos.h"

#include <algorithm>
#include <array>

namespace {

  // Ficam de fora de propósito (decisão 2 do Opus, 20/12): Calculator, Software, Discos (única tela de formatar; 21/12), baobab, IBus, Evince, Loupe,
  // Annotator e ONLYOFFICE.
  constexpr std::array<std::string_view, 19> kOcultos = {
      "org.gnome.Nautilus",    // Files: o nosso Arquivos (norvald-arquivos) atende inode/directory
      "org.gnome.Console",     // kgx: terminal é o Foot
      "debian-xterm",          // X11 via XWayland, sem motivo; Foot
      "debian-uxterm",         // idem
      "info",                  // TeXInfo: abre no terminal
      "org.gnome.SystemMonitor", // uso da máquina vai ao terminal (btop)
      "org.gnome.Music",       // Apple Music (web nosso)
      "vim",                   // entrada morta: só existe vim.tiny
      "Albion Online",         // entrada morta: o Steam não está instalado
      "TBH Task Bar Hero",     // idem
      // 21/12 (decisão dele): só serviam ao GNOME, ou já temos o nosso; escondidos, não desinstalados
      "org.gnome.Tour", // apresentação do GNOME
      "org.gnome.Extensions", // extensões do GNOME Shell
      "org.gnome.tweaks", // ajustes do GNOME
      "org.gnome.Settings", // as nossas Configurações
      "org.freedesktop.MalcontentControl", // controle parental
      "yelp", // ajuda do GNOME
      "org.gnome.Connections", // área de trabalho remota
      "org.gnome.Weather", // o clima fica na ilha
      "gnome-system-monitor-kde", // segunda entrada do Monitor
  };

} // namespace

bool appOculto(std::string_view id) {
  return std::find(kOcultos.begin(), kOcultos.end(), id) != kOcultos.end();
}
