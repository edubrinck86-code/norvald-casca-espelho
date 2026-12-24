#pragma once

// 21/12/2026 (v4, U2): os três cartões da ilha espiada (protótipo: .il-esp > .c): Próximo, Tocando e Avisos.
// Cada cartão tem tamanho fixo (a área de clique da casca não mede o filho) e mora dentro da área que
// avisa a ilha quando o ponteiro entra e sai: a máquina precisa saber de TODAS as áreas do painel, porque o ponteiro
// só "está" em uma por vez.

#include "dbus/mpris/mpris_service.h"
#include "shell/norvald/ilha_dados.h"

#include <functional>
#include <memory>
#include <string>

class Flex;
class Image;
class InputArea;
class Label;
class ProgressBar;

namespace norvald::ilha {

  struct Gancho {
    std::function<void()> entrou;
    std::function<void()> saiu;
  };

  struct Medida {
    float escala = 1.0F;
    float largura = 0.0F; // já sem escala (lógicos)
    float altura = 0.0F;
  };

  // Quem monta preenche `caminho` (a capa de fora é baixada antes; ver mpris::resolveArtworkSource).
  // A capa carrega depois, onde há o Renderer (igual aos ícones do painel do meio).
  struct CapaPendente {
    Image* imagem = nullptr;
    std::string caminho;
    bool pronto = false;
  };

  // A barra do Tocando anda no lugar: refazer o cartão a cada segundo apagaria o hover dos botões.
  struct BarraDoTempo {
    Label* passado = nullptr;
    ProgressBar* barra = nullptr;
    std::string mostrado;
    bool andar(const MprisService& mpris); // verdadeiro se mudou algo na tela
  };

  std::unique_ptr<InputArea> cartaoProximo(const ProximoCompromisso& proximo, double fracaoDia, Medida m, const Gancho& g,
                                      std::function<void()> aoClicar);
  std::unique_ptr<InputArea> cartaoTocando(MprisService* mpris, Medida m, const Gancho& g, CapaPendente& capa,
                                           BarraDoTempo& tempo);
  inline constexpr float kCapa = 56.0F;
  std::unique_ptr<InputArea> cartaoAvisos(const ResumoAvisos& resumo, const std::string& espaco, Medida m, const Gancho& g,
                                     std::function<void()> aoClicar);

} // namespace norvald::ilha
