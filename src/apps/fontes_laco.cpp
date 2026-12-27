#include "apps/fontes_laco.h"

#include "core/poll_source.h"

#include <algorithm>
#include <limits>

namespace norvald::apps {

  int FontesDoLaco::preparar(std::vector<PollSource*> fontes, std::vector<pollfd>& fds) {
    std::erase_if(m_prazos, [&](const auto& p) { return !std::ranges::contains(fontes, p.first); });
    m_vezes.clear();
    const auto agora = Relogio::now();
    int espera = -1;
    for (PollSource* fonte : fontes) {
      const std::size_t inicio = fonte->addPollFds(fds);
      m_vezes.push_back({.fonte = fonte, .inicio = inicio, .quantos = fds.size() - inicio});
      const int t = fonte->pollTimeoutMs();
      if (t < 0) {
        m_prazos.erase(fonte);
        continue;
      }
      const auto pedido = agora + std::chrono::milliseconds(t);
      const auto [i, novo] = m_prazos.try_emplace(fonte, pedido);
      if (!novo) {
        i->second = std::min(i->second, pedido);
      }
      const auto falta = std::chrono::ceil<std::chrono::milliseconds>(i->second - agora).count();
      const int ms = static_cast<int>(std::clamp<long long>(falta, 0, std::numeric_limits<int>::max()));
      espera = espera < 0 ? ms : std::min(espera, ms);
    }
    return espera;
  }

  void FontesDoLaco::despachar(const std::vector<pollfd>& fds) {
    const auto agora = Relogio::now();
    for (const Vez& v : m_vezes) {
      const auto primeiro = fds.begin() + static_cast<std::ptrdiff_t>(v.inicio);
      const bool chegou = std::any_of(primeiro, primeiro + static_cast<std::ptrdiff_t>(v.quantos),
                                      [](const pollfd& p) { return p.revents != 0; });
      const auto prazo = m_prazos.find(v.fonte);
      if (chegou || (prazo != m_prazos.end() && agora >= prazo->second)) {
        m_prazos.erase(v.fonte);
        v.fonte->dispatch(fds, v.inicio);
      }
    }
  }

} // namespace norvald::apps
