#include "system/app_scope.h"

#include "core/log.h"

#include <cctype>
#include <gio/gio.h>

namespace app_scope {

  namespace {
    constexpr Logger kLog("app_scope");
    constexpr int kPrazoMs = 3000;
  } // namespace

  std::string nomeDoGrupo(const std::string& app, int pid) {
    std::string limpo;
    for (const char c : app) {
      const auto u = static_cast<unsigned char>(c);
      limpo += (std::isalnum(u) != 0 && u < 128) || c == '.' ? c : '_';
    }
    if (limpo.size() > 80) limpo.resize(80);
    return "app-" + (limpo.empty() ? std::string("app") : limpo) + "-" + std::to_string(pid) + ".scope";
  }

  void mover(int pid, const std::string& app) {
    if (pid <= 1) return;
    GError* erro = nullptr;
    GDBusConnection* bus = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, &erro);
    if (bus != nullptr) {
      GVariantBuilder props;
      g_variant_builder_init(&props, G_VARIANT_TYPE("a(sv)"));
      const guint32 p = static_cast<guint32>(pid);
      g_variant_builder_add(&props, "(sv)", "PIDs", g_variant_new_fixed_array(G_VARIANT_TYPE_UINT32, &p, 1, sizeof p));
      g_variant_builder_add(&props, "(sv)", "Slice", g_variant_new_string("app.slice"));
      g_variant_builder_add(&props, "(sv)", "CollectMode", g_variant_new_string("inactive-or-failed"));
      GVariant* r = g_dbus_connection_call_sync(
          bus, "org.freedesktop.systemd1", "/org/freedesktop/systemd1", "org.freedesktop.systemd1.Manager",
          "StartTransientUnit", g_variant_new("(ssa(sv)a(sa(sv)))", nomeDoGrupo(app, pid).c_str(), "fail", &props, nullptr),
          nullptr, G_DBUS_CALL_FLAGS_NONE, kPrazoMs, nullptr, &erro
      );
      if (r != nullptr) g_variant_unref(r);
      g_object_unref(bus);
    }
    // o app que só passa o arquivo para a janela já aberta termina antes disto: não é defeito
    if (erro != nullptr) kLog.debug("{} ficou no grupo da sessão: {}", app, erro->message);
    g_clear_error(&erro);
  }

} // namespace app_scope
