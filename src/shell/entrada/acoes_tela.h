#pragma once

#include <functional>

namespace norvald::entrada {

  // O que os botões da tela pedem.
  struct AcoesTela {
    std::function<void()> entrar;
    std::function<void()> verSenha; // o olho do campo
    std::function<void()> trocarUsuario;
    std::function<void()> trocarSessao;
    std::function<void()> telaDeTexto;
    std::function<void()> reiniciar;
    std::function<void()> desligar;
  };

} // namespace norvald::entrada
