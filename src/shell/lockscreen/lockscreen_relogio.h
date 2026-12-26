#pragma once

#include "core/timer_manager.h"

#include <functional>
#include <memory>
#include <string>

class Flex;
class Label;
class Renderer;

namespace lockscreen {

  // Bloco central do bloqueio v4: hora grande em Libre Caslon (números de livro), data em itálico e a frase dele
  // entre dois filetes de cobre. Só texto e filetes: não toca em senha nem em autenticação.
  class LockscreenRelogio {
  public:
    LockscreenRelogio() = default;

    // Monta a árvore; quem recebe o unique_ptr a põe na cena. Chamar uma vez.
    [[nodiscard]] std::unique_ptr<Flex> montar();

    // Relê a hora local; devolve true se o texto mudou (aí o chamador pede novo layout).
    bool atualizar();
    // Liga/desliga o timer que cai no virar do minuto e chama aoMudar() se o texto mudou. Desligado, não acorda ninguém.
    void ligarTimer(std::function<void()> aoMudar);
    void desligarTimer();

    // Mede e posiciona: centrado em x, centro em ~38% da altura, sem passar de limiteInferior.
    void arrumar(Renderer& renderer, float larguraTela, float alturaTela, float limiteInferior, float margem);
    void definirVisivel(bool visivel);

  private:
    void armarTimer();

    Flex* m_raiz = nullptr;
    Label* m_hora = nullptr;
    Label* m_data = nullptr;
    std::string m_textoHora;
    std::string m_textoData;
    std::function<void()> m_aoMudar;
    Timer m_timer;
  };

} // namespace lockscreen
