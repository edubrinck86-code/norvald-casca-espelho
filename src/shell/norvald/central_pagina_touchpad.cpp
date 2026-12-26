// Norvald OS (18/12/2026): Central › Touchpad (obra N3). Tocar para clicar, velocidade, rolagem invertida e desligar o
// touchpad enquanto o mouse é usado. Grava no [input] do wayfire.ini (WayfireIni); o Wayfire relê sozinho.
// Fora, por falta de opção no Wayfire 0.9: toque com 3 dedos e "desligar sempre" (ver INTEGRACAO-mouse-touchpad.md).

#include "shell/norvald/central_panel.h"
#include "shell/norvald/central_estilo.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/norvald/wayfire_ini.h"
#include "ui/builders.h"
#include "ui/controls/slider.h"
#include "ui/controls/toggle.h"
#include "ui/style.h"

#include <charconv>
#include <memory>
#include <string>

namespace e = norvald::estilo;

namespace {

  constexpr const char* kSecao = "input";

  double lerNumero(const WayfireIni& ini, const char* chave, double padrao) {
    const auto v = ini.ler(kSecao, chave);
    double r = padrao;
    if (v && std::from_chars(v->data(), v->data() + v->size(), r).ec != std::errc{}) {
      return padrao;
    }
    return r;
  }

  // o padrão é o do Wayfire (input.xml), para a tela mostrar o que o compositor faz de fato
  bool lerBool(const WayfireIni& ini, const char* chave, bool padrao) {
    const auto v = ini.ler(kSecao, chave);
    return v ? (*v == "true" || *v == "1" || *v == "yes" || *v == "on") : padrao;
  }

  // to_chars: independe do locale (em pt_BR o printf escreveria vírgula e o Wayfire não leria)
  std::string numero(double v) {
    char b[32];
    const auto r = std::to_chars(b, b + sizeof b, v, std::chars_format::fixed, 1);
    return std::string(b, r.ptr);
  }

  void juntar(Flex& cartao, std::unique_ptr<Flex> l) {
    if (!cartao.children().empty()) {
      cartao.addChild(ui::separator({.color = norvald::central::linhaV4(), .thickness = 1.0F, .spacing = 0.0F}));
    }
    cartao.addChild(std::move(l));
  }

  std::unique_ptr<Toggle> chaveIni(const WayfireIni& ini, const char* chave, bool padrao) {
    return ui::toggle({.checked = lerBool(ini, chave, padrao), .toggleSize = ToggleSize::Small,
                       .onChange = [ini = WayfireIni(ini), chave](bool on) mutable {
                         ini.gravar(kSecao, chave, on ? "true" : "false");
                       }});
  }

} // namespace

void NorvaldCentralPanel::paginaTouchpad(Flex& c) {
  const float s = contentScale();
  c.addChild(titulo("Touchpad", "Toque, velocidade e rolagem"));

  WayfireIni ini;
  auto k = cartao();

  {
    auto l = linha("Tocar para clicar", "Um toque vale como clique");
    l->addChild(chaveIni(ini, "tap_to_click", true));
    juntar(*k, std::move(l));
  }

  // velocidade: -1 (lenta) a 1 (rápida), meio = 0; grava ao soltar, não a cada pixel arrastado
  {
    auto l = linha("Velocidade do touchpad", "Da lenta à rápida");
    auto valor = std::make_shared<double>(lerNumero(ini, "touchpad_cursor_speed", 0.0));
    l->addChild(ui::slider({.minValue = -1.0, .maxValue = 1.0, .step = 0.1, .value = *valor,
                            .trackHeight = Style::sliderTrackHeight * s, .thumbSize = Style::sliderThumbSize * s,
                            .controlHeight = Style::controlHeight * s, .wheelAdjustEnabled = false,
                            .width = 200 * s, .height = Style::controlHeight * s,
                            .onValueChanged = [valor](double v) { *valor = v; },
                            .onDragEnd = [ini, valor]() mutable {
                              ini.gravar(kSecao, "touchpad_cursor_speed", numero(*valor));
                            }}));
    juntar(*k, std::move(l));
  }

  {
    auto l = linha("Rolagem invertida", "O conteúdo acompanha o dedo, como no Mac");
    l->addChild(chaveIni(ini, "natural_scroll", false));
    juntar(*k, std::move(l));
  }

  // "Desligar o touchpad interno": o Wayfire 0.9 só tem "enquanto uso o mouse"; nunca/sempre ficam sem opção de ini
  {
    auto l = linha("Desligar o touchpad enquanto uso o mouse", "Evita toque sem querer na palma da mão");
    l->addChild(chaveIni(ini, "disable_touchpad_while_mouse", false));
    juntar(*k, std::move(l));
  }

  c.addChild(std::move(k));
}
