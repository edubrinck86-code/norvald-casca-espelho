#pragma once

// Regras puras das telas de chaves e senhas: frases, conferência da ficha e a cópia de segurança.

#include "shell/norvald/cofre_cliente.h"

#include <filesystem>
#include <string>

namespace norvald {

  class ChavesLogica {
  public:
    // a falha do serviço em português de gente; vazia para "deu certo"
    [[nodiscard]] static std::string frase(const std::string& falha, int espera);
    // o que falta preencher, ou vazio
    [[nodiscard]] static std::string falta(const CofreEntrada& item, bool mudaValor, const std::string& valor);
    // usuário, site e desde quando o valor vale
    [[nodiscard]] static std::string subtitulo(const CofreEntrada& item);
    // quem usou, quanto hoje e o limite
    [[nodiscard]] static std::string uso(const CofreEntrada& chave);
    [[nodiscard]] static std::string evento(const CofreEvento& e);
    [[nodiscard]] static std::string hora(std::int64_t quando); // "14:32" hoje, "20/12 14:32" antes
    [[nodiscard]] static std::string textoDoPedido(const CofrePedido& p);
    // endereço da API dos serviços conhecidos, pelo nome dado à chave; vazio se não souber
    [[nodiscard]] static std::string enderecoConhecido(const std::string& nome);
    // só algarismos viram limite; o resto é 0
    [[nodiscard]] static int limite(const std::string& texto);
    static void aparar(std::string& s);
    // grava em Documentos sem passar por cima de outra cópia; devolve o nome mostrável, ou vazio
    [[nodiscard]] static std::string gravarCopia(const std::string& base64);
    [[nodiscard]] static std::string gravarCopia(const std::string& base64, const std::filesystem::path& pasta);
  };

} // namespace norvald
