#pragma once

// Norvald: os espaços de trabalho no alto da ilha. Cada um é uma placa: a miniatura em cima e o nome em Caslon embaixo, na
// mesma caixa (desenho aprovado em 27/12/2026). Quem manda nos espaços é o compositor; aqui só se mostra e se escolhe.

#include "shell/norvald/ilha_fotos.h"

#include <memory>
#include <string>
#include <vector>

class Box;
class Button;
class CompositorPlatform;
class ConfigService;
class Flex;
class Image;
class Label;
class Renderer;
struct Workspace;
struct wl_output;

namespace norvald::ilha {

  // onde a janela fica dentro da tela, em partes de 1
  struct LugarDaJanela {
    float x = 0.0F;
    float y = 0.0F;
    float largura = 0.0F;
    float altura = 0.0F;
    bool operator==(const LugarDaJanela&) const = default;
  };
  struct Retangulo {
    float x = 0.0F;
    float y = 0.0F;
    float largura = 0.0F;
    float altura = 0.0F;
  };
  // vazio (tamanho zero) quando a janela não aparece na tela
  [[nodiscard]] LugarDaJanela lugarNaTela(const Retangulo& janela, const Retangulo& tela) noexcept;

  // I, II, III… do espaço; vazio fora de 1 a 39
  [[nodiscard]] std::string romano(int numero);

  class Espacos {
  public:
    Espacos(CompositorPlatform& plataforma, ConfigService* config);
    ~Espacos();

    std::unique_ptr<Flex> criar(float s);
    void atualizar(Renderer& renderer); // a cada update do painel
    void posicionar();                  // depois do layout: o losango vai para baixo do espaço aberto
    void fechar();                      // as peças morreram com o painel

  private:
    struct Janela {
      std::string id;
      LugarDaJanela lugar;
      bool operator==(const Janela&) const = default;
    };
    struct Quadro {
      std::string janela;
      Image* imagem = nullptr;
      Fotos::Foto foto;
    };
    struct Placa {
      std::string id;
      Button* botao = nullptr;
      Flex* mini = nullptr;
      Image* papel = nullptr;
      Box* aro = nullptr;
      Label* numero = nullptr;
      Label* nome = nullptr;
      std::string papelVisto;
      std::vector<Janela> janelas;
      std::vector<Quadro> quadros;
    };

    [[nodiscard]] wl_output* saida() const;
    void refazer(const std::vector<Workspace>& lista, const std::string& novo);
    Placa novaPlaca(const std::string& id, float larguraMini);
    void vestir(Placa& placa, const Workspace& w, int numero);
    void porJanelas(Placa& placa, std::vector<Janela> janelas);
    void ir(const std::string& id) const;

    CompositorPlatform& m_plataforma;
    ConfigService* m_config;
    Fotos m_fotos;
    float m_escala = 1.0F;
    float m_larguraMini = 0.0F;
    Flex* m_poco = nullptr;
    Box* m_losango = nullptr;
    Button* m_aberto = nullptr;
    std::string m_novo;
    std::vector<Placa> m_placas;
  };

} // namespace norvald::ilha
