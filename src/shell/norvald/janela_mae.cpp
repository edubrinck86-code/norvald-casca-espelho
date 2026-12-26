#include "shell/norvald/janela_mae.h"

#include "xdg-foreign-unstable-v2-client-protocol.h"

#include <string_view>
#include <wayland-client.h>

namespace norvald {

  struct JanelaMae::Partes {
    zxdg_importer_v2* importador = nullptr;
    zxdg_imported_v2* mae = nullptr;

    ~Partes() {
      if (mae != nullptr) zxdg_imported_v2_destroy(mae);
      if (importador != nullptr) zxdg_importer_v2_destroy(importador);
    }
  };

  JanelaMae::JanelaMae() = default;
  JanelaMae::~JanelaMae() = default;

  void JanelaMae::prender(wl_display* tela, wl_surface* filha, const std::string& identificador) {
    constexpr std::string_view kPrefixo = "wayland:";
    m_partes.reset();
    if (tela == nullptr || filha == nullptr || !identificador.starts_with(kPrefixo) ||
        identificador.size() == kPrefixo.size()) {
      return;
    }
    // fila própria: a ida e volta não pode despachar eventos da casca no meio da criação da janela
    wl_event_queue* fila = wl_display_create_queue(tela);
    if (fila == nullptr) return;
    auto* embrulho = static_cast<wl_display*>(wl_proxy_create_wrapper(tela));
    wl_proxy_set_queue(reinterpret_cast<wl_proxy*>(embrulho), fila);
    wl_registry* registro = wl_display_get_registry(embrulho);
    wl_proxy_wrapper_destroy(embrulho);

    auto partes = std::make_unique<Partes>();
    static const wl_registry_listener ouvinte = {
        .global =
            [](void* dados, wl_registry* r, std::uint32_t nome, const char* interface, std::uint32_t) {
              if (std::string_view(interface) == zxdg_importer_v2_interface.name) {
                static_cast<Partes*>(dados)->importador =
                    static_cast<zxdg_importer_v2*>(wl_registry_bind(r, nome, &zxdg_importer_v2_interface, 1));
              }
            },
        .global_remove = [](void*, wl_registry*, std::uint32_t) {},
    };
    wl_registry_add_listener(registro, &ouvinte, partes.get());
    wl_display_roundtrip_queue(tela, fila);
    wl_registry_destroy(registro);
    if (partes->importador != nullptr) {
      // daqui em diante os eventos (a mãe fechou) vão para a fila comum; não há o que fazer com eles
      wl_proxy_set_queue(reinterpret_cast<wl_proxy*>(partes->importador), nullptr);
      partes->mae =
          zxdg_importer_v2_import_toplevel(partes->importador, identificador.c_str() + kPrefixo.size());
      zxdg_imported_v2_set_parent_of(partes->mae, filha);
      m_partes = std::move(partes);
    }
    wl_event_queue_destroy(fila);
  }

} // namespace norvald
