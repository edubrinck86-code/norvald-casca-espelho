#include "shell/entrada/texto_entrada.h"

#include <algorithm>
#include <array>
#include <format>

namespace norvald::entrada::texto {

  namespace {
    bool continuacao(char c) { return (static_cast<unsigned char>(c) & 0xC0U) == 0x80U; }
  } // namespace

  std::string dataCurta(const std::tm& tm) {
    static constexpr std::array dias{"dom", "seg", "ter", "qua", "qui", "sex", "sáb"};
    static constexpr std::array meses{"jan", "fev", "mar", "abr", "mai", "jun",
                                      "jul", "ago", "set", "out", "nov", "dez"};
    return std::format(
        "{}, {} de {}", dias[static_cast<std::size_t>(std::clamp(tm.tm_wday, 0, 6))], tm.tm_mday,
        meses[static_cast<std::size_t>(std::clamp(tm.tm_mon, 0, 11))]
    );
  }

  std::string inicial(std::string_view nome) {
    if (nome.empty()) {
      return {};
    }
    std::size_t n = 1;
    while (n < nome.size() && continuacao(nome[n])) {
      ++n;
    }
    std::string letra(nome.substr(0, n));
    if (n == 1 && letra[0] >= 'a' && letra[0] <= 'z') {
      letra[0] = static_cast<char>(letra[0] - 'a' + 'A');
    } else if (n == 2 && static_cast<unsigned char>(letra[0]) == 0xC3U) {
      // à..þ viram À..Þ no Latin-1; ÷ não é letra
      const auto b = static_cast<unsigned char>(letra[1]);
      if (b >= 0xA0U && b <= 0xBEU && b != 0xB7U) {
        letra[1] = static_cast<char>(b - 0x20U);
      }
    }
    return letra;
  }

  std::string_view fim(std::string_view texto, std::size_t maximo) {
    std::size_t i = texto.size();
    for (std::size_t n = 0; i > 0 && n < maximo; ++n) {
      do {
        --i;
      } while (i > 0 && continuacao(texto[i]));
    }
    return texto.substr(i);
  }

} // namespace norvald::entrada::texto
