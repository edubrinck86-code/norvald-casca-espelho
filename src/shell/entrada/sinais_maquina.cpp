#include "shell/entrada/sinais_maquina.h"

#include <algorithm>
#include <fstream>
#include <string>
#include <system_error>

namespace norvald::entrada {

  namespace {
    std::string linha(const std::filesystem::path& arquivo) {
      std::ifstream f(arquivo);
      std::string s;
      std::getline(f, s);
      return s;
    }
  } // namespace

  SinaisMaquina SinaisMaquina::ler(const std::filesystem::path& classe) {
    namespace fs = std::filesystem;
    SinaisMaquina s;
    std::error_code ec;
    for (fs::directory_iterator it(classe / "power_supply", ec), fim; !ec && it != fim; it.increment(ec)) {
      // mouse e teclado sem fio também são "Battery", mas com scope Device
      if (linha(it->path() / "type") != "Battery" || linha(it->path() / "scope") == "Device") {
        continue;
      }
      int carga = 0;
      if (std::ifstream(it->path() / "capacity") >> carga) {
        s.bateria = std::clamp(carga, 0, 100);
        s.carregando = linha(it->path() / "status") == "Charging";
        break;
      }
    }
    ec.clear();
    for (fs::directory_iterator it(classe / "net", ec), fim; !ec && it != fim; it.increment(ec)) {
      std::error_code semPlaca;
      if (fs::exists(it->path() / "wireless", semPlaca)) {
        s.wifi = s.wifi.value_or(false) || linha(it->path() / "operstate") == "up";
      }
    }
    return s;
  }

} // namespace norvald::entrada
