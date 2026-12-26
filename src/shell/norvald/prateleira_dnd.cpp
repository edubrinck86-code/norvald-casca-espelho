#include "shell/norvald/prateleira_dnd.h"

#include <wayland-client.h>

#include <poll.h>
#include <unistd.h>

#include <cstring>

namespace norvald {

  namespace {
    constexpr const char* kUriList = "text/uri-list";
  }

  // ouvintes C do wayland: só repassam ao singleton
  struct PrateleiraDndOuvinte {
    static void dataOffer(void*, wl_data_device*, wl_data_offer* oferta) { PrateleiraDnd::instance().aoOferta(oferta); }
    static void enter(void*, wl_data_device*, std::uint32_t serial, wl_surface* s, wl_fixed_t x, wl_fixed_t y,
                      wl_data_offer* oferta) {
      PrateleiraDnd::instance().aoEntrar(serial, s, static_cast<float>(wl_fixed_to_double(x)),
                                         static_cast<float>(wl_fixed_to_double(y)), oferta);
    }
    static void leave(void*, wl_data_device*) { PrateleiraDnd::instance().aoSair(); }
    static void motion(void*, wl_data_device*, std::uint32_t, wl_fixed_t x, wl_fixed_t y) {
      PrateleiraDnd::instance().aoMover(static_cast<float>(wl_fixed_to_double(x)),
                                        static_cast<float>(wl_fixed_to_double(y)));
    }
    static void drop(void*, wl_data_device*) { PrateleiraDnd::instance().aoSoltar(); }
    static void selection(void*, wl_data_device*, wl_data_offer*) {} // área de transferência: não é com a gente
    static void ofertaTipo(void*, wl_data_offer* oferta, const char* tipo) {
      auto& anunciadas = PrateleiraDnd::instance().m_anunciadas;
      if (std::strcmp(tipo, kUriList) == 0) {
        anunciadas[oferta] = true;
      }
    }
    static void ofertaFonte(void*, wl_data_offer*, std::uint32_t) {}
    static void ofertaAcao(void*, wl_data_offer*, std::uint32_t) {}
  };

  PrateleiraDnd& PrateleiraDnd::instance() {
    static PrateleiraDnd d;
    return d;
  }

  void PrateleiraDnd::iniciar(wl_display* display, wl_data_device_manager* gerente, wl_seat* seat) {
    if (m_dispositivo != nullptr || gerente == nullptr || seat == nullptr) {
      return;
    }
    static const wl_data_device_listener ouvinte = {
        .data_offer = PrateleiraDndOuvinte::dataOffer,
        .enter = PrateleiraDndOuvinte::enter,
        .leave = PrateleiraDndOuvinte::leave,
        .motion = PrateleiraDndOuvinte::motion,
        .drop = PrateleiraDndOuvinte::drop,
        .selection = PrateleiraDndOuvinte::selection,
    };
    m_display = display;
    m_dispositivo = wl_data_device_manager_get_data_device(gerente, seat);
    wl_data_device_add_listener(m_dispositivo, &ouvinte, nullptr);
  }

  void PrateleiraDnd::registrarAlvo(wl_surface* superficie, Alvo alvo) {
    if (superficie != nullptr) {
      m_alvos[superficie] = std::move(alvo);
    }
  }

  void PrateleiraDnd::removerAlvo(wl_surface* superficie) {
    if (m_sobre == superficie) {
      aoSair();
    }
    m_alvos.erase(superficie);
  }

  PrateleiraDnd::Alvo* PrateleiraDnd::alvoDe(wl_surface* s) {
    const auto it = m_alvos.find(s);
    return it == m_alvos.end() ? nullptr : &it->second;
  }

  void PrateleiraDnd::aoOferta(wl_data_offer* oferta) {
    static const wl_data_offer_listener ouvinte = {
        .offer = PrateleiraDndOuvinte::ofertaTipo,
        .source_actions = PrateleiraDndOuvinte::ofertaFonte,
        .action = PrateleiraDndOuvinte::ofertaAcao,
    };
    m_anunciadas[oferta] = false;
    wl_data_offer_add_listener(oferta, &ouvinte, nullptr);
  }

  void PrateleiraDnd::aoEntrar(std::uint32_t serial, wl_surface* s, float x, float y, wl_data_offer* oferta) {
    largarOferta();
    m_oferta = oferta;
    m_ofertaTemUriList = oferta != nullptr && m_anunciadas[oferta];
    if (oferta != nullptr) {
      m_anunciadas.erase(oferta);
    }
    m_serial = serial;
    m_sobre = s;
    m_x = x;
    m_y = y;
    Alvo* alvo = alvoDe(s);
    if (alvo == nullptr || !m_ofertaTemUriList) {
      return; // não aceita: o cursor mostra "não pode soltar aqui"
    }
    wl_data_offer_accept(m_oferta, serial, kUriList);
    // copiar é o padrão; mover/copiar quem decide é o destino (aqui nenhum move o original)
    if (wl_data_offer_get_version(m_oferta) >= 3) {
      wl_data_offer_set_actions(m_oferta, WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY,
                                WL_DATA_DEVICE_MANAGER_DND_ACTION_COPY);
    }
    if (alvo->aoEntrar) {
      alvo->aoEntrar();
    }
    if (alvo->aoMover) {
      alvo->aoMover(x, y);
    }
  }

  void PrateleiraDnd::aoMover(float x, float y) {
    m_x = x;
    m_y = y;
    Alvo* alvo = alvoDe(m_sobre);
    if (alvo == nullptr || m_oferta == nullptr || !m_ofertaTemUriList) {
      return;
    }
    if (alvo->aoMover) {
      alvo->aoMover(x, y);
    }
  }

  void PrateleiraDnd::aoSair() {
    Alvo* alvo = alvoDe(m_sobre);
    const bool tinha = m_ofertaTemUriList;
    m_sobre = nullptr;
    largarOferta();
    if (alvo != nullptr && tinha && alvo->aoSair) {
      alvo->aoSair();
    }
  }

  std::string PrateleiraDnd::lerUriList() {
    int fds[2];
    if (m_oferta == nullptr || ::pipe(fds) != 0) {
      return {};
    }
    wl_data_offer_receive(m_oferta, kUriList, fds[1]);
    ::close(fds[1]);
    wl_display_flush(m_display);
    // uma lista de caminhos é pequena; espera até ~500 ms para o app de origem escrever, sem travar a casca
    std::string texto;
    char buf[4096];
    for (int tentativas = 0; tentativas < 5; ++tentativas) {
      pollfd p{fds[0], POLLIN, 0};
      if (::poll(&p, 1, 100) <= 0) {
        continue;
      }
      const ssize_t n = ::read(fds[0], buf, sizeof buf);
      if (n <= 0) {
        break; // fim: a origem fechou
      }
      texto.append(buf, static_cast<std::size_t>(n));
      tentativas = 0;
    }
    ::close(fds[0]);
    return texto;
  }

  void PrateleiraDnd::aoSoltar() {
    Alvo* alvo = alvoDe(m_sobre);
    if (alvo == nullptr || m_oferta == nullptr || !m_ofertaTemUriList) {
      return;
    }
    const std::string texto = lerUriList();
    if (alvo->aoSoltar) {
      alvo->aoSoltar(texto, m_x, m_y);
    }
    if (wl_data_offer_get_version(m_oferta) >= 3) {
      wl_data_offer_finish(m_oferta);
    }
    m_sobre = nullptr;
    largarOferta();
  }

  void PrateleiraDnd::largarOferta() {
    if (m_oferta != nullptr) {
      wl_data_offer_destroy(m_oferta);
      m_oferta = nullptr;
    }
    m_ofertaTemUriList = false;
  }

} // namespace norvald
