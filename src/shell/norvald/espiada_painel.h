#pragma once

// Norvald: a espiada. Abre sozinha quando o mouse para na hora da pílula e se recolhe quando ele sai. Um assunto por vez,
// abaixo da pílula: a roda, os dois dedos ou as bolinhas passam para o outro, e o corpo muda de tamanho na mola. Não toma o
// teclado de quem está digitando.

#include "core/timer_manager.h"
#include "shell/control_center/control_center_services.h"
#include "shell/norvald/espiada_dados.h"
#include "shell/norvald/espiada_medidas.h"
#include "shell/norvald/espiada_paginas.h"
#include "shell/panel/panel.h"

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

class Flex;
class InputArea;

namespace norvald::espiada {

  class Painel : public Panel {
  public:
    explicit Painel(const ControlCenterServices& servicos) : m_svc(servicos) {}

    void create() override;
    void onOpen(std::string_view contexto) override;
    void onClose() override;
    void onPonteiro(bool dentro) override;

    float preferredWidth() const override { return scaled(kMaior.largura + 2.0F * kSombra); }
    float preferredHeight() const override { return scaled(kMaior.altura + kSombraTopo + kSombra); }
    std::string panelScreenPosition() const override { return "top_center"; }
    LayerShellKeyboard keyboardMode() const override { return LayerShellKeyboard::None; }
    bool hasDecoration() const override { return false; }
    // fecha quando o ponteiro sai; sem isso o clique fora não chegaria ao app de trás
    bool dismissOnOutsideClick() const override { return false; }

  private:
    struct Dados {
      Proximo proximo;
      std::string tocando; // tudo o que muda a página da música, menos a posição
      const Notification* aviso = nullptr; // o mais novo entre os não vistos
      Tom tom = Tom::Comum;                // o mais grave entre os não vistos
    };
    struct Folha {
      Assunto qual;
      Tamanho tamanho;
      InputArea* area = nullptr;
      Flex* bolinha = nullptr;
    };

    void doLayout(Renderer& renderer, float largura, float altura) override;
    void doUpdate(Renderer& renderer) override;

    [[nodiscard]] Dados ler() const;
    [[nodiscard]] static std::string assinatura(const Dados& d);
    void refazer();
    void refazerBolinhas();
    void irPara(std::size_t indice);
    void posicionar();
    void agirNoAviso(std::uint32_t id, const std::string& chave);

    ControlCenterServices m_svc;
    Flex* m_raiz = nullptr;
    Flex* m_corpo = nullptr;     // o fundo, que estica com a mola
    InputArea* m_area = nullptr; // a superfície toda: a roda vale em qualquer ponto; as páginas moram dentro
    Flex* m_bolinhas = nullptr;
    std::vector<Folha> m_folhas;
    std::size_t m_indice = 0;
    float m_posicao = 0.0F; // entre dois assuntos enquanto a mola corre
    float m_nascido = 1.0F; // 0 do tamanho da pílula, 1 do tamanho do assunto
    Tamanho m_tamanho = kMaior;
    std::chrono::steady_clock::time_point m_apertou; // último botão apertado aqui dentro
    Timer m_relogio;
    Capa m_capa;
    Barra m_barra;
    std::unordered_set<std::string> m_capasBaixando;
    std::shared_ptr<void> m_vivo = std::make_shared<int>(0);
    std::string m_assinatura;
    bool m_suja = true;
  };

} // namespace norvald::espiada
