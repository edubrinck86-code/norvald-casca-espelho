#include "shell/norvald/efeito_toque.h"

#include "render/animation/animation_manager.h"
#include "render/animation/motion_service.h"
#include "render/scene/node.h"
#include "shell/norvald/botao_cobre.h"
#include "shell/norvald/efeito_curvas.h"
#include "shell/norvald/norvald_estilo.h"
#include "ui/controls/button.h"
#include "ui/controls/flex.h"

#include <algorithm>

namespace e = norvald::estilo;

namespace norvald::efeito {

  namespace {

    constexpr float kEsticaX = 1.10F;
    constexpr float kEsticaY = 0.92F;
    constexpr float kAssentaDe = 0.84F;

    // volta de (x, y) a 1 com a mola; o dono é o próprio nó, então ele morrer cancela
    void voltar(AnimationManager* anim, Node* no, float x, float y) {
      if (no == nullptr) {
        return;
      }
      if (anim == nullptr) {
        no->setScale(1.0F, 1.0F);
        return;
      }
      anim->animate(
          0.0F, 1.0F, kMolaMs, Easing::Linear,
          [no, x, y](float t) {
            const float m = mola(t);
            no->setScale(x + (1.0F - x) * m, y + (1.0F - y) * m);
          },
          [no] { no->setScale(1.0F, 1.0F); }, no
      );
    }

  } // namespace

  std::uint32_t cascata(AnimationManager* anim, Node* pai, float escala, int porGrupo) {
    if (anim == nullptr || pai == nullptr || pai->children().empty()) {
      return 0;
    }
    porGrupo = std::max(porGrupo, 1);
    const int filhos = static_cast<int>(pai->children().size());
    const int grupos = (filhos + porGrupo - 1) / porGrupo;
    // a lista de filhos pode mudar durante a onda (busca refaz a grade): lê de novo a cada quadro
    auto aplicar = [pai, escala, porGrupo](float ms) {
      const auto& fs = pai->children();
      for (std::size_t i = 0; i < fs.size(); ++i) {
        const float p = progressoCascata(ms, static_cast<int>(i) / porGrupo);
        fs[i]->setOpacity(p);
        fs[i]->setTranslate(0.0F, (1.0F - p) * kCascataDeslocamento * escala);
      }
    };
    aplicar(0.0F);
    const float total = duracaoCascata(grupos);
    return anim->animate(0.0F, total, total, Easing::Linear, aplicar, {}, pai);
  }

  void aperto(AnimationManager* anim, Node* cartao, Node* quadro, bool apertado) {
    if (cartao == nullptr || !MotionService::instance().enabled()) {
      return;
    }
    if (apertado) {
      cartao->setScale(kApertoEscala, kApertoEscala);
      if (quadro != nullptr) {
        quadro->setScale(kEsticaX, kEsticaY);
      }
      return;
    }
    voltar(anim, cartao, kApertoEscala, kApertoEscala);
    if (quadro != nullptr) {
      voltar(anim, quadro, kEsticaX, kEsticaY);
    }
  }

  void assenta(AnimationManager* anim, Node* quadro) {
    if (anim == nullptr || quadro == nullptr || !MotionService::instance().enabled()) {
      return;
    }
    voltar(anim, quadro, kAssentaDe, kAssentaDe);
  }

  void concluir(AnimationManager* anim, Button* botao) {
    if (anim == nullptr || botao == nullptr) {
      return;
    }
    botao->setCustomPalette(paletaBotao(true, true));
    anim->animateTimer(
        0.0F, 1.0F, kConclusaoMs, Easing::Linear, [](float) {},
        [botao] { botao->setCustomPalette(paletaBotao(true, false)); }, botao
    );
  }

  void prepararBotao(std::function<AnimationManager*()> anim, Button& botao) {
    Button* b = &botao;
    botao.setOnPress([anim = std::move(anim), b](float, float, bool apertado) {
      aperto(anim ? anim() : nullptr, b, nullptr, apertado);
    });
  }

  void anel(AnimationManager* anim, Flex* campo, std::function<void()> aoFim) {
    if (anim == nullptr || campo == nullptr) {
      return;
    }
    auto cor = [](float a) { return norvald::estilo::cobre(a); };
    campo->setBorder(cor(0.45F), 2.0F);
    anim->animate(
        0.0F, 1.0F, kAnelMs, Easing::Linear,
        [campo, cor](float t) { campo->setBorder(cor(0.45F * (1.0F - entradaForte(t))), 2.0F); },
        [aoFim = std::move(aoFim)] {
          if (aoFim) {
            aoFim();
          }
        },
        campo
    );
  }

  std::uint32_t contar(AnimationManager* anim, const void* dono, int alvo, std::function<void(int)> mostrar,
                       std::function<void()> aoFim) {
    if (anim == nullptr || !mostrar) {
      return 0;
    }
    mostrar(0);
    return anim->animate(
        0.0F, kContadorMs, kContadorMs, Easing::Linear,
        [alvo, mostrar = std::move(mostrar)](float ms) { mostrar(valorContador(ms, alvo)); }, std::move(aoFim), dono
    );
  }

} // namespace norvald::efeito
