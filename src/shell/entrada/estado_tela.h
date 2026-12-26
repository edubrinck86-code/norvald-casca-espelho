#pragma once

#include <cstddef>
#include <string>

namespace norvald::entrada {

  // Tudo o que muda na tela. Igual em todas as telas ligadas; leva a senha só enquanto a pessoa pede para vê-la.
  struct EstadoTela {
    std::string usuario;
    std::string sessao;
    std::string pergunta = "Senha";
    std::string aberto; // texto à vista: pergunta que não é segredo, ou senha com o olho aberto
    std::size_t ocultos = 0;
    bool secreta = true; // só o segredo tem olho
    bool vendo = false;
    std::string aviso;
    bool erro = false;
    bool ocupada = false;
    bool variosUsuarios = false;
    bool variasSessoes = false;
    bool confirmaReiniciar = false;
    bool confirmaDesligar = false;
  };

} // namespace norvald::entrada
