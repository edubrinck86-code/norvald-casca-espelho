#include "shell/entrada/aparencia_entrada.h"

#include "shell/entrada/recado_entrada.h"
#include "theme/fixed_palette.h"
#include "theme/fixed_palette_json.h"
#include "theme/palette.h"
#include "theme/palette_transform.h"
#include "ui/palette.h"

#include <fstream>
#include <system_error>

namespace norvald::entrada {

  std::string AparenciaEntrada::aplicar(const std::filesystem::path& pasta, const std::filesystem::path& pastaDaPessoa) {
    const auto recado = RecadoEntrada::ler(pastaDaPessoa);
    namespace tema = noctalia::theme;
    if (const auto arquivo = tema::parsePaletteFile(pasta / "paleta.json")) {
      auto gerada = tema::expandFixedPalettes(arquivo->dark.palette, arquivo->light.palette);
      std::ifstream ini;
      if (recado) {
        (void)tema::applySurfaceTint(gerada, recado->surfaceTint);
        (void)tema::applyAccent(gerada, recado->accent);
      } else {
        ini.open(pasta / "aparencia.ini");
      }
      std::string linha;
      while (std::getline(ini, linha)) {
        if (linha.starts_with("surface_tint=")) {
          (void)tema::applySurfaceTint(gerada, linha.substr(13));
        } else if (linha.starts_with("accent=")) {
          (void)tema::applyAccent(gerada, linha.substr(7));
        }
      }
      setPalette(tema::mapGeneratedPaletteMode(recado && recado->claro ? gerada.light : gerada.dark));
    }
    if (recado && !recado->fundo.empty()) {
      return recado->fundo;
    }
    for (const char* nome : {"fundo.jpg", "fundo.png"}) {
      std::error_code ec;
      if (std::filesystem::is_regular_file(pasta / nome, ec)) {
        return (pasta / nome).string();
      }
    }
    return {};
  }

} // namespace norvald::entrada
