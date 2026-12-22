#pragma once

// 21/12/2026 (v4, U2): os três cartões da ilha espiada (protótipo: .il-esp > .c): Próximo, Tocando e Avisos.
// Cada cartão tem tamanho fixo (a área de clique da casca não mede o filho) e uma área transparente por cima que
// avisa a ilha quando o ponteiro entra e sai: a máquina precisa saber de TODAS as áreas do painel, porque o ponteiro
// só "está" em uma por vez.

#include "dbus/mpris/mpris_service.h"
#include "shell/norvald/ilha_dados.h"

#include <functional>
#include <memory>
#include <string>

class Flex;
class Image;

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

  // A capa carrega depois, onde há o Renderer (igual aos ícones do painel do meio).
  struct CapaPendente {
    Image* imagem = nullptr;
    std::string caminho;
    bool pronto = false;
  };

  // "file:///x/y.jpg" -> "/x/y.jpg"; capa remota (http) ou vazia -> vazio (o cartão mostra o quadro de cobre)
  std::string caminhoDaCapa(const std::string& artUrl);

  std::unique_ptr<Flex> cartaoProximo(const ProximoCompromisso& proximo, double fracaoDia, Medida m, const Gancho& g,
                                      std::function<void()> aoClicar);
  std::unique_ptr<Flex> cartaoTocando(MprisService* mpris, Medida m, const Gancho& g, CapaPendente& capa);
  std::unique_ptr<Flex> cartaoAvisos(const ResumoAvisos& resumo, const std::string& espaco, Medida m, const Gancho& g,
                                     std::function<void()> aoClicar);

} // namespace norvald::ilha
