#pragma once

// Norvald: o relevo do que flutua (ilha e dock). A luz vem de cima à esquerda; tecla sobe, poço é cavado, apertar afunda.
// Medidas do protótipo aprovado em 27/12/2026 (norvald-distro/docs/os/v4/prototipo-ilha-27-12.html). As cores saem dos
// papéis do tema; a sombra é do desenho do fundo (RectRelief), sem desfoque ao vivo.
//
// Quem quer relevo abre um Escopo enquanto monta a tela: os controles deles que nascem ali dentro já saem esculpidos.
// Fora dele nada muda, então Configurações, menus e o Luciole seguem no vidro de sempre.

#include "render/core/render_styles.h"
#include "ui/palette.h"

#include <functional>

class Box;
class Flex;

namespace norvald::relevo {

  using Retoque = std::function<void(RoundedRectStyle&)>;

  [[nodiscard]] ColorSpec bandeja() noexcept; // o corpo da ilha
  [[nodiscard]] ColorSpec pedra() noexcept;   // coluna que sobe da bandeja
  [[nodiscard]] ColorSpec poco() noexcept;    // trilho, campo, lista cavada
  [[nodiscard]] ColorSpec tecla() noexcept;
  [[nodiscard]] ColorSpec teclaAlta() noexcept; // com o mouse em cima
  [[nodiscard]] ColorSpec vazia() noexcept;     // o círculo do ícone desligado
  [[nodiscard]] Color luz() noexcept;
  [[nodiscard]] Color sombra() noexcept;

  void subir(RoundedRectStyle& s, float tamanho = 1.0F);
  void afundar(RoundedRectStyle& s, float tamanho = 1.0F);
  // tom de cima e de baixo da mesma peça
  void degrade(RoundedRectStyle& s, float forca);
  void degradeDeTecla(RoundedRectStyle& s);
  void degradeDeCobre(RoundedRectStyle& s);

  // peças prontas; acompanham a troca de tema
  void pedra(Flex& f, float raio);
  void poco(Flex& f, float raio, float tamanho = 1.0F);
  void tecla(Flex& f, float raio, float tamanho = 1.0F);

  class Escopo {
  public:
    Escopo() noexcept;
    ~Escopo();
    Escopo(const Escopo&) = delete;
    Escopo& operator=(const Escopo&) = delete;
  };
  [[nodiscard]] bool ativo() noexcept;

} // namespace norvald::relevo
