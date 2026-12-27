#pragma once

// Norvald: os relógios de outras cidades na página do clima. Vivem e morrem com a página, e o timer junto.

#include <memory>

class Flex;

namespace norvald {

  std::unique_ptr<Flex> montarRelogiosFuso(float escala);

} // namespace norvald
