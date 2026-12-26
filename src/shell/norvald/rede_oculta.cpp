#include "shell/norvald/rede_oculta.h"

#include <chrono>
#include <cstdint>
#include <vector>

namespace norvald {

  namespace {
    const sdbus::ServiceName kNm{"org.freedesktop.NetworkManager"};
    const sdbus::ObjectPath kNmRaiz{"/org/freedesktop/NetworkManager"};
    constexpr auto kIfNm = "org.freedesktop.NetworkManager";
    constexpr auto kIfDispositivo = "org.freedesktop.NetworkManager.Device";
    constexpr auto kIfPerfil = "org.freedesktop.NetworkManager.Settings.Connection";
    constexpr auto kIfPropriedades = "org.freedesktop.DBus.Properties";
    constexpr std::uint32_t kTipoWifi = 2;
    constexpr std::uint32_t kGravarNoDisco = 0x01;
  } // namespace

  RedeOculta::Ajustes
  RedeOculta::montarAjustes(const std::string& ssid, SegurancaOculta seguranca, const std::string& senha) {
    Ajustes a;
    a["connection"]["type"] = sdbus::Variant{std::string("802-11-wireless")};
    a["connection"]["id"] = sdbus::Variant{ssid};
    a["802-11-wireless"]["ssid"] = sdbus::Variant{std::vector<std::uint8_t>(ssid.begin(), ssid.end())};
    a["802-11-wireless"]["mode"] = sdbus::Variant{std::string("infrastructure")};
    a["802-11-wireless"]["hidden"] = sdbus::Variant{true};
    if (seguranca != SegurancaOculta::Aberta) {
      a["802-11-wireless-security"]["key-mgmt"] =
          sdbus::Variant{std::string(seguranca == SegurancaOculta::Wpa3 ? "sae" : "wpa-psk")};
      a["802-11-wireless-security"]["psk"] = sdbus::Variant{senha};
    }
    return a;
  }

  sdbus::IConnection& RedeOculta::conexao() {
    if (!m_conexao) {
      m_conexao = sdbus::createSystemBusConnection();
    }
    return *m_conexao;
  }

  std::string RedeOculta::dispositivoWifi() {
    auto nm = sdbus::createProxy(conexao(), kNm, kNmRaiz);
    std::vector<sdbus::ObjectPath> dispositivos;
    nm->callMethod("GetDevices").onInterface(kIfNm).storeResultsTo(dispositivos);
    for (const auto& d : dispositivos) {
      auto proxy = sdbus::createProxy(conexao(), kNm, d);
      sdbus::Variant tipo;
      proxy->callMethod("Get").onInterface(kIfPropriedades).withArguments(kIfDispositivo, "DeviceType").storeResultsTo(tipo);
      if (tipo.get<std::uint32_t>() == kTipoWifi) {
        return d;
      }
    }
    return {};
  }

  ResultadoOculta RedeOculta::conectar(const std::string& ssid, SegurancaOculta seguranca, const std::string& senha) {
    ResultadoOculta r;
    try {
      const std::string dispositivo = dispositivoWifi();
      if (dispositivo.empty()) {
        r.erro = "Este computador não tem Wi-Fi.";
        return r;
      }
      auto nm = sdbus::createProxy(conexao(), kNm, kNmRaiz);
      const std::map<std::string, sdbus::Variant> opcoes{{"persist", sdbus::Variant{std::string("memory")}}};
      sdbus::ObjectPath perfil;
      sdbus::ObjectPath ativa;
      std::map<std::string, sdbus::Variant> extra;
      // "/" no ponto de acesso: o NM procura a rede pelo nome (é assim que ele acha uma oculta)
      nm->callMethod("AddAndActivateConnection2")
          .onInterface(kIfNm)
          .withArguments(montarAjustes(ssid, seguranca, senha), sdbus::ObjectPath{dispositivo}, sdbus::ObjectPath{"/"}, opcoes)
          .storeResultsTo(perfil, ativa, extra);
      r.ok = true;
      r.perfil = perfil;
    } catch (const sdbus::Error& e) {
      r.erro = "O sistema recusou o pedido de conexão.";
      (void)e;
    }
    return r;
  }

  void RedeOculta::salvarNoDisco(const std::string& perfil) {
    if (perfil.empty()) {
      return;
    }
    try {
      auto p = sdbus::createProxy(conexao(), kNm, sdbus::ObjectPath{perfil});
      const Ajustes vazio;
      const std::map<std::string, sdbus::Variant> args;
      std::map<std::string, sdbus::Variant> resultado;
      p->callMethod("Update2").onInterface(kIfPerfil).withArguments(vazio, kGravarNoDisco, args).storeResultsTo(resultado);
    } catch (const sdbus::Error&) {
    }
  }

  void RedeOculta::descartar(const std::string& perfil) {
    if (perfil.empty()) {
      return;
    }
    try {
      auto p = sdbus::createProxy(conexao(), kNm, sdbus::ObjectPath{perfil});
      p->callMethod("Delete").onInterface(kIfPerfil);
    } catch (const sdbus::Error&) {
    }
  }

} // namespace norvald
