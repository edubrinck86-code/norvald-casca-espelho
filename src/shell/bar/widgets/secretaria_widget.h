#pragma once

// 26/12/2026: a Secretária na pílula. Quieta quando não há nada; um ponto enquanto trabalha; de cobre quando ela terminou
// ou espera um sim (o brilho da pílula é do NotificationWidget, dono único da sombra).

#include "shell/bar/widget.h"
#include "shell/norvald/estado_secretaria.h"

class Glyph;
class Node;

class SecretariaWidget : public Widget {
public:
  void create() override;

private:
  void doLayout(Renderer& renderer, float containerWidth, float containerHeight) override;
  void doUpdate(Renderer& renderer) override;
  void sincronizar();

  Glyph* m_glyph = nullptr;
  Node* m_ponto = nullptr;
  norvald::EstadoDela m_estado = norvald::EstadoDela::Parada;
};
