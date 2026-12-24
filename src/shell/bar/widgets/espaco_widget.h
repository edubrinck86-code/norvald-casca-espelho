#pragma once

// Norvald OS (14/12/2026): a pílula da esquerda do protótipo (#pil-esq): ícone em musgo e o nome do espaço
// de trabalho aberto. Clicar abre o cartão "Espaços de trabalho" (painel "espacos"). Troca os números 1 2 3 4.

#include "shell/bar/widget.h"

#include <string>

class CompositorPlatform;
class Glyph;
class InputArea;
class Label;
struct wl_output;

class EspacoWidget : public Widget {
public:
  EspacoWidget(CompositorPlatform& platform, wl_output* output);

  void create() override;

private:
  void doLayout(Renderer& renderer, float containerWidth, float containerHeight) override;
  void doUpdate(Renderer& renderer) override;
  std::string nomeAtivo() const;

  CompositorPlatform& m_platform;
  wl_output* m_output = nullptr;
  Glyph* m_glyph = nullptr;
  Label* m_nome = nullptr;
  std::string m_ultimo;
};
