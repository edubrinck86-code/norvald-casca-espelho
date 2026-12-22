#include "shell/norvald/listas_conexao.h"

#include <algorithm>

namespace norvald {

  // o NetworkManager lista um ponto por BSSID: fica uma rede por nome (a mais forte), a ativa e as salvas primeiro
  std::vector<AccessPointInfo> redeLista(const INetworkService& net) {
    std::vector<AccessPointInfo> out;
    for (const auto& ap : net.accessPoints()) {
      if (ap.ssid.empty()) {
        continue;
      }
      const auto it = std::ranges::find(out, ap.ssid, &AccessPointInfo::ssid);
      if (it == out.end()) {
        out.push_back(ap);
      } else if (ap.active || (!it->active && ap.strength > it->strength)) {
        *it = ap;
      }
    }
    std::ranges::stable_sort(out, [&net](const AccessPointInfo& a, const AccessPointInfo& b) {
      if (a.active != b.active) {
        return a.active;
      }
      const bool sa = net.hasSavedConnection(a.ssid);
      const bool sb = net.hasSavedConnection(b.ssid);
      if (sa != sb) {
        return sa;
      }
      return a.strength > b.strength;
    });
    constexpr std::size_t kMax = 8;
    if (out.size() > kMax) {
      out.resize(kMax);
    }
    return out;
  }

  std::string bluetoothSub(const BluetoothDeviceInfo& d) {
    std::string sub = d.connecting ? "Conectando…" : d.connected ? "Conectado" : d.paired ? "Pareado" : "Perto de você";
    if (d.hasBattery) {
      sub += " · bateria " + std::to_string(static_cast<int>(d.batteryPercent)) + "%";
    }
    return sub;
  }

  // conectados primeiro, depois pareados, depois o que está só por perto (ordem estável pelo nome)
  std::vector<BluetoothDeviceInfo> bluetoothLista(const std::vector<BluetoothDeviceInfo>& todos) {
    std::vector<BluetoothDeviceInfo> out;
    for (const auto& d : todos) {
      if (!d.alias.empty()) {
        out.push_back(d);
      }
    }
    std::ranges::stable_sort(out, [](const BluetoothDeviceInfo& a, const BluetoothDeviceInfo& b) {
      if (a.connected != b.connected) {
        return a.connected;
      }
      if (a.paired != b.paired) {
        return a.paired;
      }
      return a.alias < b.alias;
    });
    constexpr std::size_t kMax = 8;
    if (out.size() > kMax) {
      out.resize(kMax);
    }
    return out;
  }

} // namespace norvald
