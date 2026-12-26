#pragma once

// A fileira de relógios de outras cidades na ficha do clima. Vive e morre com a ficha, e o timer junto.

#include <memory>

class Flex;

namespace norvald {

  std::unique_ptr<Flex> montarRelogiosFuso(float escala);

} // namespace norvald
