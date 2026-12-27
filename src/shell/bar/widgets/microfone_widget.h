#pragma once

// Norvald OS (20/12/2026, G6): indicador de microfone na barra. Só aparece enquanto algum app grava
// (decisão em norvald::microfoneEmUso); clicar abre Central > Som, onde fica o mudo do microfone.

#include "render/scene/tooltip_content.h"
#include "shell/bar/widget.h"

#include <string>

class Glyph;
class InputArea;
class PipeWireService;

class MicrofoneWidget : public Widget {
public:
  explicit MicrofoneWidget(PipeWireService* pipewire);

  void create() override;

private:
  void doLayout(Renderer& renderer, float containerWidth, float containerHeight) override;
  void doUpdate(Renderer& renderer) override;
  void sincronizar();

  PipeWireService* m_pipewire = nullptr;
  InputArea* m_area = nullptr;
  Glyph* m_glyph = nullptr;
  bool m_emUso = false;
  std::string m_dica;
};
