#pragma once

#include <chrono>
#include <cstddef>
#include <poll.h>
#include <unordered_map>
#include <vector>

class PollSource;

namespace norvald::apps {

  // Quem acorda o programa em cada volta do laço. Só é chamada a fonte que recebeu algo ou cujo prazo venceu; o prazo
  // conta desde o primeiro pedido, para outra fonte acordando sem parar não adiar o relógio desta.
  class FontesDoLaco {
  public:
    // acrescenta os descritores e devolve a espera em ms (-1 = sem prazo)
    [[nodiscard]] int preparar(std::vector<PollSource*> fontes, std::vector<pollfd>& fds);
    void despachar(const std::vector<pollfd>& fds);

  private:
    using Relogio = std::chrono::steady_clock;
    struct Vez {
      PollSource* fonte = nullptr;
      std::size_t inicio = 0;
      std::size_t quantos = 0;
    };
    std::vector<Vez> m_vezes;
    std::unordered_map<PollSource*, Relogio::time_point> m_prazos;
  };

} // namespace norvald::apps
