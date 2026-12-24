#pragma once

// 20/12/2026: a lista da página Bluetooth da Central, sem o corte em 8 do painel rápido (listas_conexao.cpp). Com
// vários aparelhos BLE por perto, os 3 lugares que sobravam para "novos" escondiam o teclado que ele queria parear.

#include "dbus/bluetooth/bluetooth_service.h"

#include <string>
#include <vector>

namespace norvald {

  struct BluetoothListaCompleta {
    std::vector<BluetoothDeviceInfo> pareados;    // conectados primeiro, depois por nome
    std::vector<BluetoothDeviceInfo> descobertos; // só os que anunciam nome, os mais perto primeiro
  };

  // BlueZ usa o endereço com hífens como nome quando o aparelho não anuncia nenhum
  bool bluetoothTemNome(const BluetoothDeviceInfo& d);

  // o nome para mostrar: alias, ou o endereço quando não há nome (só pareados podem aparecer assim)
  std::string bluetoothRotulo(const BluetoothDeviceInfo& d);

  BluetoothListaCompleta bluetoothListaCompleta(const std::vector<BluetoothDeviceInfo>& todos);

} // namespace norvald
