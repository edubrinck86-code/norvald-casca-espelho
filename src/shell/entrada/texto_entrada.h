#pragma once

#include <cstddef>
#include <ctime>
#include <string>
#include <string_view>

namespace norvald::entrada::texto {

  // "qui, 24 de dez": pt-BR à mão, a entrada roda sem o locale da pessoa
  [[nodiscard]] std::string dataCurta(const std::tm& tm);
  // Primeira letra do nome para o retrato, maiúscula mesmo com acento ("" se não houver nome)
  [[nodiscard]] std::string inicial(std::string_view nome);
  // Os últimos `maximo` caracteres inteiros: quem digita precisa ver o fim, não o começo
  [[nodiscard]] std::string_view fim(std::string_view texto, std::size_t maximo);

} // namespace norvald::entrada::texto
