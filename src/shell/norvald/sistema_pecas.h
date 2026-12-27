#pragma once

// 22/12/2026: o que o painel Sistema e o menu dos ícones (Bluetooth, Wi-Fi, som) mostram igual: o deslizante e a lista
// de redes, aparelhos e saídas de som. Saiu de rapido_panel.cpp quando os ícones da ilha ganharam menu.

#include "shell/control_center/control_center_services.h"

#include <functional>
#include <memory>
#include <string>
#include <vector>

class AnimationManager;
class Flex;
class Glyph;
class Slider;

namespace norvald::sistema {

  struct Item {
    std::string nome;
    std::string sub;
    std::string glyph;
    std::string botao; // vazio = sem botão
    bool principal = false;
    std::function<void()> acao;
  };

  // `painel`: o id de quem mostra a lista (é ele que se atualiza ou se fecha depois da ação)
  std::vector<Item> itensDeRede(const ControlCenterServices& svc, const std::string& painel);
  std::vector<Item> itensDeBluetooth(const ControlCenterServices& svc, const std::string& painel);
  std::vector<Item> itensDeSaida(const ControlCenterServices& svc, const std::string& painel);

  // muda quando algo visível muda; refazer a lista só nesse caso preserva o hover
  std::string assinatura(const std::vector<Item>& itens);

  // troca os filhos de `lista` pelos itens e, no fim, "Mais opções" (abre `secao` nas Configurações)
  void montarLista(Flex& lista, std::vector<Item> itens, const ControlCenterServices& svc, const std::string& painel,
                   const std::string& secao, float escala, std::function<AnimationManager*()> anim);

  // a linha do painel Sistema e dos menus: pedra que sobe, no relevo da ilha
  void pecaDeRelevo(Flex& f, float escala);

  std::unique_ptr<Flex> deslizante(const char* glyph, const char* titulo, Glyph** icone, Slider** slider, float escala,
                                   std::function<void(double)> aoMudar, double maximo = 100.0);

} // namespace norvald::sistema
