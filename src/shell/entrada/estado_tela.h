#pragma once

#include <cstddef>
#include <string>

namespace norvald::entrada {

  // Tudo o que muda na tela. Igual em todas as telas ligadas; nunca leva a senha, só quantos caracteres tem.
  struct EstadoTela {
    std::string usuario;
    std::string sessao;
    std::string pergunta = "Senha";
    std::string aberto; // resposta visível (pergunta que não é segredo)
    std::size_t ocultos = 0;
    std::string aviso;
    bool erro = false;
    bool ocupada = false;
    bool variosUsuarios = false;
    bool variasSessoes = false;
    bool confirmaReiniciar = false;
    bool confirmaDesligar = false;
  };

} // namespace norvald::entrada
