#pragma once

// Norvald OS (20/12/2026, F2): a janela "Desligar o computador?" (e Reiniciar, Sair), decisão "à prova de idiotas"
// de 15/12. Todo caminho que desliga, reinicia ou sai passa pelo SessionActionRunner::invoke, que pede esta janela.
// O botão que já vem em foco é o Cancelar: Enter sozinho nunca desliga.

#include "shell/panel/panel.h"

#include <functional>
#include <string>

class Button;
class Flex;
class Renderer;

class ConfirmaSessaoPanel : public Panel {
public:
  // Guarda o pedido e abre a janela. aoConfirmar roda depois que a janela fecha.
  void pedir(std::string acao, std::function<void()> aoConfirmar);

  void create() override;
  void onOpen(std::string_view context) override;
  void onClose() override;
  bool handleGlobalKey(std::uint32_t sym, std::uint32_t modifiers, bool pressed, bool preedit, bool repeat) override;

  float preferredWidth() const override;
  float preferredHeight() const override;
  bool hasDecoration() const override { return true; }
  LayerShellKeyboard keyboardMode() const override { return LayerShellKeyboard::Exclusive; }
  PanelPlacement panelPlacement() const noexcept override { return PanelPlacement::Floating; }
  std::string panelScreenPosition() const override { return "center"; }
  bool wantsCloseAnimation() const noexcept override { return false; }

private:
  void doLayout(Renderer& renderer, float width, float height) override;
  void confirmar();
  void cancelar();
  void pintarFoco();

  std::string m_acao;
  std::function<void()> m_aoConfirmar;
  // true entre pedir() e o create() da abertura: o openPanel destrói o painel aberto antes de criar o novo, e
  // esse onClose não pode apagar o pedido que acabou de chegar.
  bool m_pendente = false;

  Flex* m_raiz = nullptr;
  Button* m_botaoCancelar = nullptr;
  Button* m_botaoConfirmar = nullptr;
  int m_foco = 0; // 0 = Cancelar, 1 = confirmar
};
