#pragma once

// Norvald: a moldura fixa da ilha aberta. Os espaços e a busca em cima e os atalhos embaixo são os mesmos em toda página;
// só o miolo troca. Os atalhos são os deles (lista [control_center] shortcuts), com clique, clique direito e roda.

#include "compositors/workspace_backend.h"
#include "config/config_types.h"
#include "shell/control_center/control_center_services.h"

#include <memory>
#include <string>
#include <vector>

class Box;
class Button;
class Flex;
class Shortcut;

namespace norvald::ilha {

  class Moldura {
  public:
    explicit Moldura(const ControlCenterServices& servicos);
    ~Moldura();

    std::unique_ptr<Flex> espacos(float s);
    std::unique_ptr<Flex> busca(float s);
    std::unique_ptr<Flex> atalhos(float s);

    void atualizar();  // a cada update do painel
    void posicionar(); // depois do layout: o losango vai para baixo do espaço aberto
    void fechar();     // as peças morreram com o painel

  private:
    struct Atalho {
      std::unique_ptr<Shortcut> atalho;
      Button* botao = nullptr;
    };

    void refazerEspacos();
    void refazerAtalhos();

    ControlCenterServices m_svc;
    float m_escala = 1.0F;

    Flex* m_espacos = nullptr;
    Box* m_losango = nullptr;
    Button* m_aberto = nullptr;
    std::vector<Workspace> m_vistos;

    Flex* m_faixa = nullptr;
    std::vector<Atalho> m_atalhos; // vivem entre uma abertura e outra, como na página inicial deles
    std::vector<ShortcutConfig> m_lista;
    PluginsConfig m_plugins;
  };

  // I, II, III… do espaço; vazio fora de 1 a 39
  [[nodiscard]] std::string romano(int numero);

} // namespace norvald::ilha
