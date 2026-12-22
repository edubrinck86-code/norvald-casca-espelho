#include "shell/norvald/bluetooth_lista_completa.h"

#include <algorithm>
#include <cctype>

namespace norvald {

  namespace {

    std::string minusculas(std::string s) {
      std::ranges::transform(s, s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
      return s;
    }

    std::string enderecoComHifens(std::string s) {
      std::ranges::replace(s, ':', '-');
      return minusculas(std::move(s));
    }

  } // namespace

  bool bluetoothTemNome(const BluetoothDeviceInfo& d) {
    return !d.alias.empty() && minusculas(d.alias) != enderecoComHifens(d.address);
  }

  std::string bluetoothRotulo(const BluetoothDeviceInfo& d) {
    if (bluetoothTemNome(d)) {
      return d.alias;
    }
    return d.address.empty() ? d.alias : d.address;
  }

  BluetoothListaCompleta bluetoothListaCompleta(const std::vector<BluetoothDeviceInfo>& todos) {
    BluetoothListaCompleta out;
    for (const auto& d : todos) {
      if (d.paired) {
        out.pareados.push_back(d);
      } else if (bluetoothTemNome(d)) {
        out.descobertos.push_back(d);
      }
    }
    std::ranges::stable_sort(out.pareados, [](const BluetoothDeviceInfo& a, const BluetoothDeviceInfo& b) {
      if (a.connected != b.connected) {
        return a.connected;
      }
      return minusculas(bluetoothRotulo(a)) < minusculas(bluetoothRotulo(b));
    });
    std::ranges::stable_sort(out.descobertos, [](const BluetoothDeviceInfo& a, const BluetoothDeviceInfo& b) {
      if (a.hasRssi != b.hasRssi) {
        return a.hasRssi;
      }
      if (a.hasRssi && a.rssi != b.rssi) {
        return a.rssi > b.rssi;
      }
      return minusculas(a.alias) < minusculas(b.alias);
    });
    return out;
  }

} // namespace norvald
