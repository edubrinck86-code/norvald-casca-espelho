#include "shell/norvald/bateria_saude.h"

#include <cmath>
#include <filesystem>
#include <fstream>

namespace norvald {

  namespace fs = std::filesystem;

  namespace {

    std::string lerTexto(const fs::path& p) {
      std::ifstream f(p);
      std::string l;
      std::getline(f, l);
      return l;
    }

    std::optional<double> lerNumero(const fs::path& p) {
      const auto t = lerTexto(p);
      if (t.empty()) return std::nullopt;
      try {
        return std::stod(t);
      } catch (...) {
        return std::nullopt;
      }
    }

  } // namespace

  std::string SaudeBateria::descricao() const {
    std::string d;
    if (saudePorcento) d = std::to_string(*saudePorcento) + "% da capacidade de fábrica";
    if (ciclos) d += (d.empty() ? "" : " \xC2\xB7 ") + std::to_string(*ciclos) + (*ciclos == 1 ? " ciclo" : " ciclos");
    return d;
  }

  SaudeBateria BateriaSaude::ler(const std::string& pasta) {
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(pasta, ec)) {
      const auto& d = e.path();
      // só a bateria do sistema (não mouse nem teclado, que têm scope=Device)
      if (lerTexto(d / "type") != "Battery" || lerTexto(d / "scope") == "Device") continue;
      SaudeBateria s;
      // baterias reportam em energia (µWh) ou em carga (µAh); a razão serve para os dois
      for (const auto* par : {"energy", "charge"}) {
        const auto cheia = lerNumero(d / (std::string(par) + "_full"));
        const auto fabrica = lerNumero(d / (std::string(par) + "_full_design"));
        if (cheia && fabrica && *fabrica > 0.0) {
          s.saudePorcento = static_cast<int>(std::lround(*cheia / *fabrica * 100.0));
          break;
        }
      }
      // o kernel devolve 0 quando a bateria não conta ciclos: melhor não mostrar
      if (const auto c = lerNumero(d / "cycle_count"); c && *c > 0.0) s.ciclos = static_cast<int>(*c);
      if (s.conhecida()) return s;
    }
    return {};
  }

} // namespace norvald
