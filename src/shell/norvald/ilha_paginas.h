#pragma once

// 25/12/2026: as páginas da ilha espiada, uma por vez: Secretária, Aviso, Tocando, Próximo e Foco. Cada uma é a área do ponteiro com
// o conteúdo dentro, porque o que fica na frente sem receber ponteiro engole o mouse e a ilha fecharia (22/12).

#include "dbus/mpris/mpris_service.h"
#include "notification/notification.h"
#include "shell/norvald/estado_secretaria.h"
#include "shell/norvald/ilha_dados.h"
#include "shell/norvald/ilha_medidas.h"
#include "shell/norvald/pomodoro.h"

#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

class Image;
class InputArea;
class Label;
class ProgressBar;

namespace norvald::ilha {

  struct Gancho {
    std::function<void()> entrou;
    std::function<void()> saiu;
    std::function<void()> apertou; // botão de dentro da página, na hora em que desce
  };

  // Quem monta preenche `caminho` (a capa de fora é baixada antes; ver mpris::resolveArtworkSource).
  // A capa carrega depois, onde há o Renderer (igual aos ícones do painel do meio).
  struct CapaPendente {
    Image* imagem = nullptr;
    std::string caminho;
    bool pronto = false;
  };

  // A barra do Tocando anda no lugar: refazer a página a cada segundo apagaria o hover dos botões.
  struct BarraDoTempo {
    Label* passado = nullptr;
    ProgressBar* barra = nullptr;
    std::string mostrado;
    bool andar(const MprisService& mpris); // verdadeiro se mudou algo na tela
  };

  using Acoes = std::vector<std::pair<std::string, std::string>>; // chave, rótulo

  std::unique_ptr<InputArea> paginaAviso(const Notification& aviso, const Acoes& acoes, float s, const Gancho& g,
                                         std::function<void()> aoClicar, std::function<void(const std::string&)> aoAgir);
  std::unique_ptr<InputArea> paginaTocando(MprisService& mpris, float s, const Gancho& g, CapaPendente& capa,
                                           BarraDoTempo& tempo, std::function<void()> aoClicar);
  std::unique_ptr<InputArea> paginaProximo(const FichaProximo& ficha, float s, const Gancho& g,
                                           std::function<void()> aoClicar);
  std::unique_ptr<InputArea> paginaSecretaria(const FichaSecretaria& ficha, float s, const Gancho& g,
                                              std::function<void()> aoAbrir);
  std::unique_ptr<InputArea> paginaFoco(const Pomodoro& foco, float s, const Gancho& g, std::function<void()> aoClicar,
                                        std::function<void()> aoParar);

} // namespace norvald::ilha
