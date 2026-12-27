#include "shell/norvald/rede_lista.h"

#include <algorithm>

namespace norvald {

  std::vector<AccessPointInfo> redeListaCompleta(
      const std::vector<AccessPointInfo>& pontos, const std::function<bool(const std::string&)>& salva
  ) {
    std::vector<AccessPointInfo> out;
    for (const auto& ap : pontos) {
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
    std::ranges::stable_sort(out, [&salva](const AccessPointInfo& a, const AccessPointInfo& b) {
      if (a.active != b.active) {
        return a.active;
      }
      const bool sa = salva(a.ssid);
      const bool sb = salva(b.ssid);
      if (sa != sb) {
        return sa;
      }
      return a.strength > b.strength;
    });
    return out;
  }

} // namespace norvald
