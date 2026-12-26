#pragma once

// Regras puras do Cofre: nome legível, origem, busca e agrupamento.

#include "shell/norvald/cofre_dados.h"

#include <string>
#include <string_view>
#include <vector>

namespace norvald {

  class CofreLogica {
  public:
    // minúsculas sem acento, para "agencia" achar "Agência"
    [[nodiscard]] static std::string dobrar(std::string_view s);
    [[nodiscard]] static std::string nome(const CofreItem& item);
    // app ou site; endereço vira só o domínio (caminho e usuário:senha da URL ficam de fora)
    [[nodiscard]] static std::string origem(const CofreItem& item);
    [[nodiscard]] static std::string usuario(const CofreItem& item);
    [[nodiscard]] static std::string subtitulo(const CofreItem& item);
    [[nodiscard]] static std::string nomeColecao(const CofreColecao& colecao);
    [[nodiscard]] static bool bate(const CofreItem& item, std::string_view busca);
    // padrão primeiro, itens por nome; com busca, só os cofres que têm achado
    [[nodiscard]] static std::vector<CofreColecao> agrupar(std::vector<CofreColecao> colecoes, std::string_view busca);
    // UTF-8 válido e sem byte de controle (fora \t \n \r): dá para mostrar e copiar como texto
    [[nodiscard]] static bool ehTexto(std::string_view bytes);
  };

} // namespace norvald
