// Norvald OS (18/12/2026): Central › Mouse (obra N2). Só o que o botão-a-botão manda entrar: velocidade do ponteiro,
// trocar o botão principal e restaurar. Grava no [input] do wayfire.ini (WayfireIni); o Wayfire relê sozinho.

#include "shell/norvald/central_panel.h"
#include "shell/norvald/central_estilo.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/norvald/wayfire_ini.h"
#include "shell/panel/panel_manager.h"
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

} // namespace

void NorvaldCentralPanel::paginaMouse(Flex& c) {
  const float s = contentScale();
  c.addChild(titulo("Mouse", "Ponteiro e botões"));

  WayfireIni ini;
  auto k = cartao();

  // velocidade: -1 (lenta) a 1 (rápida), meio = 0; grava ao soltar, não a cada pixel arrastado
  {
    auto l = linha("Velocidade do ponteiro", "Da lenta à rápida");
    auto valor = std::make_shared<double>(lerNumero(ini, "mouse_cursor_speed", 0.0));
    l->addChild(ui::slider({.minValue = -1.0, .maxValue = 1.0, .step = 0.1, .value = *valor,
                            .trackHeight = Style::sliderTrackHeight * s, .thumbSize = Style::sliderThumbSize * s,
                            .controlHeight = Style::controlHeight * s, .wheelAdjustEnabled = false,
                            .width = 200 * s, .height = Style::controlHeight * s,
                            .onValueChanged = [valor](double v) { *valor = v; },
                            .onDragEnd = [ini, valor]() mutable {
                              ini.gravar(kSecao, "mouse_cursor_speed", numero(*valor));
                            }}));
    juntar(*k, std::move(l));
  }

  // 18/12/2026, decisão dele: "rolagem controlada" não existe no Wayfire; fica a velocidade da rolagem (fator, 1 = normal)
  {
    auto l = linha("Velocidade da rolagem", "Quanto a página anda a cada giro da roda");
    auto valor = std::make_shared<double>(lerNumero(ini, "mouse_scroll_speed", 1.0));
    l->addChild(ui::slider({.minValue = 0.2, .maxValue = 3.0, .step = 0.1, .value = *valor,
                            .trackHeight = Style::sliderTrackHeight * s, .thumbSize = Style::sliderThumbSize * s,
                            .controlHeight = Style::controlHeight * s, .wheelAdjustEnabled = false,
                            .width = 200 * s, .height = Style::controlHeight * s,
                            .onValueChanged = [valor](double v) { *valor = v; },
                            .onDragEnd = [ini, valor]() mutable {
                              ini.gravar(kSecao, "mouse_scroll_speed", numero(*valor));
                            }}));
    juntar(*k, std::move(l));
  }

  // o Wayfire só tem um interruptor de canhoto e ele vale para o mouse e para o touchpad
  {
    auto l = linha("Trocar o botão principal", "O botão da direita passa a ser o principal");
    l->addChild(ui::toggle({.checked = lerBool(ini, "left_handed_mode", false), .toggleSize = ToggleSize::Small,
                            .onChange = [ini](bool on) mutable {
                              ini.gravar(kSecao, "left_handed_mode", on ? "true" : "false");
                            }}));
    juntar(*k, std::move(l));
  }

  {
    auto l = linha("Restaurar cursor", "Volta a velocidade e o botão principal ao normal");
    l->addChild(ui::button({.text = "Restaurar", .fontSize = e::tLegenda * s,
                            .customPalette = norvald::central::botao(false), .paddingV = e::rGrupo * s,
                            .paddingH = e::rBloco * s, .radius = norvald::central::kRaioLinha * s, .onClick = [this, ini]() mutable {
                              ini.gravar(kSecao, "mouse_cursor_speed", "0.0");
                              ini.gravar(kSecao, "mouse_scroll_speed", "1.0");
                              ini.gravar(kSecao, "left_handed_mode", "false");
                              m_paginaSuja = true;
                              PanelManager::instance().refreshPanel("central");
                            }}));
    juntar(*k, std::move(l));
  }

  c.addChild(std::move(k));
}
