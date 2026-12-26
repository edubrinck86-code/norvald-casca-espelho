#include "shell/norvald/rodar_app.h"

#include "compositors/compositor_platform.h"
#include "system/process.h"

#include <iterator>

namespace norvald {

  bool rodarApp(std::vector<std::string> comando, CompositorPlatform* plataforma) {
    std::vector<std::string> args{"systemd-run", "--user", "--scope", "--quiet", "--collect", "--"};
    args.insert(args.end(), std::make_move_iterator(comando.begin()), std::make_move_iterator(comando.end()));
    const std::string senha =
        plataforma != nullptr ? plataforma->requestActivationToken(plataforma->lastPointerSurface()) : std::string{};
    return process::runAsync(args, senha);
  }

} // namespace norvald
