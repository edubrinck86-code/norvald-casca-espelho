#pragma once

// Norvald: a moldura fixa da ilha aberta. Os espaços e a busca em cima e os atalhos embaixo são os mesmos em toda página;
// só o miolo troca. Os atalhos são os deles (lista [control_center] shortcuts), com clique, clique direito e roda.

#include "config/config_types.h"
#include "shell/control_center/control_center_services.h"
#include "shell/norvald/ilha_espacos.h"

#include <memory>
#include <string>
#include <vector>

class Button;
class Flex;
class Label;
class Renderer;
class Shortcut;

namespace norvald::ilha {

  class Moldura {
  public:
    explicit Moldura(const ControlCenterServices& servicos);
    ~Moldura();

    std::unique_ptr<Flex> espacos(float s);
    // busca em cima; embaixo, o nome da página, os botões dela e o de fechar
    std::unique_ptr<Flex> lado(float s, std::unique_ptr<Flex> botoes);
    void onde(const std::string& pagina);
    std::unique_ptr<Flex> atalhos(float s);

    void atualizar(Renderer& renderer); // a cada update do painel
    void posicionar();                  // depois do layout
    void fechar();                      // as peças morreram com o painel

  private:
    struct Atalho {
      std::unique_ptr<Shortcut> atalho;
      Button* botao = nullptr;
      std::string tipo;
    };

    std::unique_ptr<Flex> busca(float s);
    void refazerAtalhos();
    void vestirAtalhos();

    ControlCenterServices m_svc;
    float m_escala = 1.0F;

    std::unique_ptr<Espacos> m_espacos;
    Label* m_onde = nullptr;
    std::string m_pagina;

    Flex* m_faixa = nullptr;
    std::vector<Atalho> m_atalhos; // vivem entre uma abertura e outra, como na página inicial deles
    std::vector<ShortcutConfig> m_lista;
    PluginsConfig m_plugins;
  };

} // namespace norvald::ilha
