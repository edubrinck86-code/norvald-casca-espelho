#pragma once

// Norvald OS (21/12/2026, UX v4): recebe o arrasto de arquivo do Wayland (wl_data_device) e entrega aos "alvos"
// registrados (a borda lateral e a prateleira). Não existe sinal global de "alguém começou a arrastar": só a
// superfície que está sob o ponteiro recebe enter. Por isso a borda esquerda é o gatilho (o arrasto chega nela), e
// a prateleira, já aberta, recebe o resto do caminho até soltar nos destinos.
// Só funciona depois de iniciar() com o wl_data_device_manager (ver INTEGRACAO-U7: o WaylandConnection precisa
// expor esse global). Sem isso, não faz nada, e nada quebra.

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

struct wl_data_device;
struct wl_data_device_manager;
struct wl_data_offer;
struct wl_seat;
struct wl_surface;
struct wl_display;

namespace norvald {

  class PrateleiraDnd {
  public:
    struct Alvo {
      std::function<void()> aoEntrar;                  // o arrasto chegou nesta superfície
      std::function<void(float x, float y)> aoMover;   // coordenadas locais à superfície
      std::function<void()> aoSair;                    // saiu sem soltar (ou foi cancelado: Esc)
      std::function<void(const std::string& uriList, float x, float y)> aoSoltar; // texto bruto do text/uri-list
    };

    static PrateleiraDnd& instance();

    void iniciar(wl_display* display, wl_data_device_manager* gerente, wl_seat* seat);
    [[nodiscard]] bool ativo() const noexcept { return m_dispositivo != nullptr; }
    void registrarAlvo(wl_surface* superficie, Alvo alvo);
    void removerAlvo(wl_surface* superficie);

  private:
    PrateleiraDnd() = default;
    friend struct PrateleiraDndOuvinte;

    Alvo* alvoDe(wl_surface* s);
    void aoOferta(wl_data_offer* oferta);
    void aoEntrar(std::uint32_t serial, wl_surface* s, float x, float y, wl_data_offer* oferta);
    void aoMover(float x, float y);
    void aoSair();
    void aoSoltar();
    std::string lerUriList();
    void largarOferta();

    wl_display* m_display = nullptr;
    wl_data_device* m_dispositivo = nullptr;
    wl_data_offer* m_oferta = nullptr; // a do arrasto em curso
    bool m_ofertaTemUriList = false;
    std::uint32_t m_serial = 0;
    wl_surface* m_sobre = nullptr;
    float m_x = 0.0F;
    float m_y = 0.0F;
    std::unordered_map<wl_surface*, Alvo> m_alvos;
    // ofertas anunciadas em data_offer ainda sem enter (cada uma com os tipos que oferece)
    std::unordered_map<wl_data_offer*, bool> m_anunciadas;
  };

} // namespace norvald
