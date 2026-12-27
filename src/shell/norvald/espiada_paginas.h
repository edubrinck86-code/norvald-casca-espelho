#pragma once

// Norvald: os assuntos da espiada: Aviso, Tocando e Próximo. Cada página é a área do clique com o conteúdo dentro.

#include "dbus/mpris/mpris_service.h"
#include "notification/notification.h"
#include "shell/norvald/espiada_dados.h"
#include "shell/norvald/espiada_medidas.h"

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class Image;
class InputArea;
class Label;
class ProgressBar;

namespace norvald::espiada {

  // Quem monta preenche `caminho`; a imagem carrega depois, onde há o Renderer.
  struct Capa {
    Image* imagem = nullptr;
    std::string caminho;
    bool pronta = false;
  };

  // A barra anda no lugar: refazer a página a cada segundo apagaria o botão que está com o mouse em cima.
  struct Barra {
    Label* passado = nullptr;
    ProgressBar* barra = nullptr;
    std::string mostrado;
    bool andar(const MprisService& mpris); // verdadeiro se mudou algo na tela
  };

  using Acoes = std::vector<std::pair<std::string, std::string>>; // chave, rótulo

  std::unique_ptr<InputArea> paginaAviso(const Notification& aviso, const Acoes& acoes, float s, std::function<void()> aoClicar,
                                         std::function<void(const std::string&)> aoAgir);
  std::unique_ptr<InputArea> paginaTocando(MprisService& mpris, float s, Capa& capa, Barra& barra,
                                           std::function<void()> aoClicar, std::function<void()> apertou);
  std::unique_ptr<InputArea> paginaProximo(const Proximo& ficha, float s, std::function<void()> aoClicar);

} // namespace norvald::espiada
