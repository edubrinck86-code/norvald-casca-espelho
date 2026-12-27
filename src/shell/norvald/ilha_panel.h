#pragma once

// A ilha espiada: abre sozinha quando o mouse para na pílula da hora (IlhaControle) e fecha com folga de 300 ms.
// 25/12/2026 (ele): uma página por vez (Secretária, Aviso, Tocando, Próximo, Foco), ABAIXO da pílula, sem cobri-la. A roda, os dois
// dedos ou as bolinhas passam a página; o corpo muda de tamanho na mola. Sem teclado: não rouba o foco de quem digita.

#include "shell/norvald/nivel_do_aviso.h"
#include "shell/control_center/control_center_services.h"
#include "shell/norvald/ilha_paginas.h"
#include "core/timer_manager.h"
#include "shell/panel/panel.h"
#include "ui/controls/flex.h"

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace lockscreen {
  class LockscreenChuvaNode;
}

class Box;
class InputArea;

class NorvaldIlhaPanel : public Panel {
public:
  explicit NorvaldIlhaPanel(ControlCenterServices services);
  ~NorvaldIlhaPanel() override;

  void create() override;
  void onOpen(std::string_view context) override;
  void onClose() override;

  float preferredWidth() const override;
  float preferredHeight() const override;
  PanelPlacement panelPlacement() const noexcept override { return PanelPlacement::Floating; }
  std::string panelScreenPosition() const override { return "top_center"; }
  float zetaDaMola() const override { return 0.74F; } // quique Leve (ele, 25/12)
  void corpoDaMola(float x, float largura, float altura) override;
  float revelaDaLargura() const override { return norvald::ilha::kLarguraPilula; }
  std::optional<std::pair<float, float>> tamanhoDoCorpo() const override;
  LayerShellKeyboard keyboardMode() const override { return LayerShellKeyboard::None; }
  bool hasDecoration() const override { return false; }
  // fecha por saída do ponteiro (IlhaControle), não por clique fora: sem click shield, o clique chega ao app de trás
  bool dismissOnOutsideClick() const override { return false; }

private:
  struct Dados {
    norvald::FichaProximo proximo;
    std::string tocando; // assinaturaTocando
    norvald::FichaSecretaria ela;
    std::int64_t foco = 0; // minutos que faltam no Foco; 0 = parado
    const Notification* aviso = nullptr; // o mais novo entre os não vistos
    norvald::TomDoAviso tom = norvald::TomDoAviso::Comum; // o mais grave entre os não vistos
  };
  struct Folha {
    norvald::ilha::Pagina qual;
    norvald::ilha::Tamanho tamanho;
    InputArea* area = nullptr;
    Flex* bolinha = nullptr;
  };

  void doLayout(Renderer& renderer, float width, float height) override;
  void doUpdate(Renderer& renderer) override;

  [[nodiscard]] Dados lerDados() const;
  [[nodiscard]] static std::string assinatura(const Dados& d);
  void refazerPaginas();
  void refazerBolinhas();
  void irPara(std::size_t indice);
  void posicionar();
  void agirNoAviso(std::uint32_t id, const std::string& chave);
  void ligarChuva();

  ControlCenterServices m_svc;
  lockscreen::LockscreenChuvaNode* m_chuva = nullptr;
  std::chrono::steady_clock::time_point m_chuvaPasso;
  Flex* m_raiz = nullptr;
  InputArea* m_area = nullptr; // pega o ponteiro na superfície toda; as páginas moram dentro
  Box* m_corpo = nullptr; // o fundo, que estica com a mola
  Flex* m_bolinhas = nullptr;
  std::vector<Folha> m_folhas;
  std::size_t m_indice = 0;
  std::chrono::steady_clock::time_point m_apertou; // último botão apertado dentro da ilha
  float m_posicao = 0.0F; // entre páginas enquanto a mola corre
  norvald::ilha::Tamanho m_tamanho = norvald::ilha::kMaior;
  Timer m_relogio; // enquanto aberta: confere a cada 1 s se algo mudou (player, aviso, minuto) e só então redesenha
  norvald::ilha::CapaPendente m_capa;
  norvald::ilha::BarraDoTempo m_tempo;
  std::unordered_set<std::string> m_capasBaixando;
  std::shared_ptr<void> m_vivo = std::make_shared<int>(0);
  std::string m_assinatura;
  bool m_suja = true;
};
