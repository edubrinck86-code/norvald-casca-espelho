#include "shell/norvald/clima_ficha.h"

#include "shell/norvald/amplitude_clima.h"
#include "shell/norvald/relogios_fuso.h"

#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/ilha_dados.h"
#include "shell/norvald/relevo.h"
#include "ui/builders.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace e = norvald::estilo;

namespace {

  constexpr float kLarguraDias = 252.0F;  // coluna da lista da semana
  constexpr float kLarguraBarra = 74.0F;  // barra de amplitude
  constexpr float kLarguraDia = 36.0F;
  constexpr float kLarguraGrau = 28.0F;

  std::unique_ptr<Flex> cartao(float s) {
    // 25/12: a ficha mora no painel da ilha, então segue o relevo dela
    auto c = ui::column({.align = FlexAlign::Stretch, .gap = e::rGrupo * s, .paddingV = e::rGrupo * s,
                         .paddingH = e::rBloco * s});
    norvald::relevo::poco(*c, e::raioCartao * s);
    return c;
  }

  // trilho da semana, trecho do dia em destaque e, só hoje, o ponto da temperatura atual
  std::unique_ptr<Node> barra(norvald::TrechoDaBarra trecho, std::optional<float> ponto, float s) {
    const float largura = kLarguraBarra * s;
    const float fio = e::rColado * s;
    const float bola = e::rGrupo * s;
    auto no = std::make_unique<Node>();
    no->setSize(largura, bola);
    const auto peca = [&no](float x, float y, float w, float h, const ColorSpec& cor) {
      auto caixa = ui::box({.fill = cor, .radius = h / 2.0F, .width = w, .height = h});
      caixa->setPosition(x, y);
      no->addChild(std::move(caixa));
    };
    peca(0.0F, (bola - fio) / 2.0F, largura, fio, e::linha());
    peca(trecho.inicio * largura, (bola - fio) / 2.0F, std::max(fio, (trecho.fim - trecho.inicio) * largura), fio,
         e::cobre());
    if (ponto) peca(*ponto * (largura - bola), 0.0F, bola, bola, e::tinta());
    return no;
  }

} // namespace

std::vector<WeatherForecastHour> norvald::proximasHoras(const std::vector<WeatherForecastHour>& horas,
                                                        const std::string& agoraIso, std::size_t n) {
  std::vector<WeatherForecastHour> saida;
  const std::string desde = agoraIso.substr(0, 13); // "AAAA-MM-DDTHH"
  for (const auto& h : horas) {
    if (saida.size() >= n) {
      break;
    }
    if (h.timeIso.size() >= 13 && h.timeIso.compare(0, 13, desde) >= 0) {
      saida.push_back(h);
    }
  }
  return saida;
}

std::string norvald::horaDoIso(const std::string& iso) {
  const auto t = iso.find('T');
  return t == std::string::npos || iso.size() < t + 6 ? std::string() : iso.substr(t + 1, 5);
}

std::string norvald::diaDaSemanaCurto(const std::string& dataIso) {
  static constexpr std::array<const char*, 7> kDia = {"dom.", "seg.", "ter.", "qua.", "qui.", "sex.", "sáb."};
  if (dataIso.size() < 10) {
    return {};
  }
  int a = 0, m = 0, d = 0;
  try {
    a = std::stoi(dataIso.substr(0, 4));
    m = std::stoi(dataIso.substr(5, 2));
    d = std::stoi(dataIso.substr(8, 2));
  } catch (...) {
    return {};
  }
  // Sakamoto: dia da semana do calendário gregoriano, 0 = domingo
  static constexpr int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  if (m < 1 || m > 12) {
    return {};
  }
  if (m < 3) {
    --a;
  }
  return kDia[static_cast<std::size_t>((a + a / 4 - a / 100 + a / 400 + t[m - 1] + d) % 7)];
}


std::string norvald::tituloDoClima(const std::vector<WeatherForecastHour>& horas, int codigoAgora) {
  const std::string agora = WeatherService::descriptionForCode(codigoAgora);
  if (codigoDeChuva(codigoAgora)) {
    return agora;
  }
  const auto chuva = std::ranges::find_if(horas, [](const auto& h) { return codigoDeChuva(h.weatherCode); });
  if (chuva == horas.end() || horaDoIso(chuva->timeIso).empty()) {
    return agora;
  }
  return std::format("{}, chuva às {} h", agora, std::stoi(horaDoIso(chuva->timeIso)));
}

// 26/12 (protótipo aprovado): só o clima, sem o nome da cidade, sem trocar fuso e sem "Voltar"
std::unique_ptr<Flex> norvald::montarFichaClima(const WeatherService& clima, float s) {
  const auto& w = clima.snapshot();
  const auto graus = [&clima](double c) { return std::format("{:.0f}°", clima.displayTemperature(c)); };
  const auto doze = proximasHoras(w.forecastHours, w.current.timeIso, 12);

  auto ficha = ui::column({.align = FlexAlign::Stretch, .gap = e::e3 * s, .paddingV = e::e4 * s, .paddingH = e::e4 * s,
                           .flexGrow = 1.0F});
  auto corpo = ui::row({.align = FlexAlign::Stretch, .gap = e::e4 * s});
  auto esquerda = ui::column({.align = FlexAlign::Stretch, .justify = FlexJustify::SpaceBetween, .gap = e::e3 * s,
                              .flexGrow = 1.0F});

  std::string linha;
  if (w.current.apparentTemperatureC.has_value()) linha = "Sensação de " + graus(*w.current.apparentTemperatureC) + ", ";
  linha += std::format("vento {:.0f} km/h, umidade {}%", w.current.windSpeedKmh, w.current.relativeHumidityPercent);
  if (w.current.uvIndex >= 1.0) linha += std::format(", UV {:.0f}", w.current.uvIndex);
  esquerda->addChild(ui::row(
      {.align = FlexAlign::Center, .gap = e::e4 * s},
      ui::label({.text = graus(w.current.temperatureC), .fontSize = e::tHeroi * s,
                 .fontFamily = std::string(e::fonteSerifa), .color = e::tinta()}),
      ui::column({.align = FlexAlign::Stretch, .gap = 2 * s, .flexGrow = 1.0F},
                 ui::label({.text = tituloDoClima(doze, w.current.weatherCode), .fontSize = e::tTitulo * s,
                            .fontFamily = std::string(e::fonteSerifa), .color = e::tinta(), .maxLines = 1}),
                 ui::label({.text = linha, .fontSize = e::tLegenda * s, .color = e::tinta2(), .maxLines = 1}))));

  if (!doze.empty()) {
    auto faixa = cartao(s);
    auto fila = ui::row({.align = FlexAlign::Start});
    for (std::size_t i = 0; i < std::min<std::size_t>(8, doze.size()); ++i) {
      const auto& h = doze[i];
      const auto hora = horaDoIso(h.timeIso);
      auto col = ui::column(
          {.align = FlexAlign::Center, .gap = 3 * s, .paddingV = e::rColado * s, .radius = e::raioLinha * s, .flexGrow = 1.0F},
          ui::label({.text = hora.empty() ? std::string(" ") : std::format("{} h", std::stoi(hora)),
                     .fontSize = e::tLegenda * s, .color = e::tinta3()}),
          ui::glyph({.glyph = std::string(WeatherService::glyphForCode(h.weatherCode, h.isDay)),
                     .glyphSize = e::iLista * s, .color = e::ambar()}),
          ui::label({.text = graus(h.temperatureC), .fontSize = e::tCorpo * s, .color = e::tinta()}));
      if (codigoDeChuva(h.weatherCode)) { // a hora de chuva sobe
        col->setFill(norvald::relevo::tecla());
        col->setBackgroundFinish(norvald::relevo::alto(0.6F));
      }
      fila->addChild(std::move(col));
    }
    faixa->addChild(std::move(fila));
    esquerda->addChild(std::move(faixa));
  }
  corpo->addChild(std::move(esquerda));

  // a semana em lista: mín, barra na escala da semana, máx
  if (!w.forecastDays.empty()) {
    double semanaMin = w.forecastDays.front().temperatureMinC;
    double semanaMax = w.forecastDays.front().temperatureMaxC;
    for (const auto& d : w.forecastDays) {
      semanaMin = std::min(semanaMin, d.temperatureMinC);
      semanaMax = std::max(semanaMax, d.temperatureMaxC);
    }
    auto lista = cartao(s);
    lista->setMinWidth(kLarguraDias * s);
    lista->setMaxWidth(kLarguraDias * s);
    lista->setJustify(FlexJustify::SpaceBetween);
    lista->setGap(e::rColado * s);
    for (std::size_t i = 0; i < w.forecastDays.size() && i < 6; ++i) {
      const auto& d = w.forecastDays[i];
      std::optional<float> ponto;
      if (i == 0) ponto = norvald::posicaoNaSemana(w.current.temperatureC, semanaMin, semanaMax);
      auto item = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s});
      item->addChild(ui::label({.text = i == 0 ? std::string("hoje") : norvald::diaDaSemanaCurto(d.dateIso),
                                .fontSize = e::tLegenda * s, .color = i == 0 ? e::tinta() : e::tinta2(),
                                .minWidth = kLarguraDia * s, .maxLines = 1}));
      item->addChild(ui::glyph({.glyph = std::string(WeatherService::glyphForCode(d.weatherCode, true)),
                                .glyphSize = e::iTexto * s, .color = e::ambar()}));
      item->addChild(ui::row({.flexGrow = 1.0F}));
      item->addChild(ui::label({.text = graus(d.temperatureMinC), .fontSize = e::tLegenda * s, .color = e::tinta3(),
                                .minWidth = kLarguraGrau * s, .textAlign = TextAlign::End}));
      item->addChild(barra(norvald::trechoNaSemana(d.temperatureMinC, d.temperatureMaxC, semanaMin, semanaMax), ponto, s));
      item->addChild(ui::label({.text = graus(d.temperatureMaxC), .fontSize = e::tLegenda * s, .color = e::tinta(),
                                .minWidth = kLarguraGrau * s}));
      lista->addChild(std::move(item));
    }
    corpo->addChild(std::move(lista));
  }
  ficha->addChild(std::move(corpo));
  ficha->addChild(norvald::montarRelogiosFuso(s));
  return ficha;
}
