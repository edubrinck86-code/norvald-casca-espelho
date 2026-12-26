#pragma once

// 26/12/2026: abre um app nosso com arquivos, no grupo de memória dele (fora do da tela, 24/12) e com o crachá que deixa
// a janela subir. Já aberto, o app recebe os arquivos na janela que existe.

#include <string>
#include <vector>

class CompositorPlatform;

namespace norvald {

  bool rodarApp(std::vector<std::string> comando, CompositorPlatform* plataforma = nullptr);

} // namespace norvald
