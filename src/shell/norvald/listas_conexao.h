#pragma once

// Norvald OS (15/12/2026): as listas de redes e de aparelhos Bluetooth, iguais nas Configurações e no painel rápido.
// Saíram de central_panel.cpp quando o painel rápido ganhou as listas (ele: "se eu quiser desabilitar somente meu
// fone, ou meu mouse, ou mudar a rede").

#include "dbus/bluetooth/bluetooth_service.h"
#include "dbus/network/inetwork_service.h"

#include <string>
#include <vector>

namespace norvald {

  // uma rede por nome (a mais forte), a ativa e as salvas primeiro; no máximo 8
  std::vector<AccessPointInfo> redeLista(const INetworkService& net);

  // "Conectado · bateria 80%", "Pareado", "Perto de você"
  std::string bluetoothSub(const BluetoothDeviceInfo& d);

  // conectados primeiro, depois pareados, depois o que está só por perto; no máximo 8
  std::vector<BluetoothDeviceInfo> bluetoothLista(const std::vector<BluetoothDeviceInfo>& todos);

} // namespace norvald
