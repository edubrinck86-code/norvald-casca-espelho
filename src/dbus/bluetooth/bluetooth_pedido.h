#pragma once

// 20/12/2026: regras puras dos pedidos do agente BlueZ (PIN, passkey, confirmação, autorização). Sem D-Bus, para
// poderem ser testadas. Motivo: K380s e M650 emparelhavam e caíam (19/12); o DisplayPasskey não tem resposta no
// BlueZ e, se o Cancel não chegasse, o pedido ficava preso e recusava todos os seguintes.

#include "dbus/bluetooth/bluetooth_agent.h"
#include "dbus/bluetooth/bluetooth_service.h"

#include <cstdint>
#include <optional>
#include <string>

namespace bluetooth_pedido {

  // pedido que espera resposta do usuário e passou disto fica "preso": libera o lugar do próximo
  inline constexpr std::int64_t kLimiteComRespostaMs = 60'000;
  // só exibir um código (o aparelho confirma sozinho): some logo
  inline constexpr std::int64_t kLimiteExibicaoMs = 30'000;

  // DisplayPasskey e DisplayPinCode: o código é mostrado para ser digitado no aparelho
  bool ehExibicao(BluetoothPairingKind tipo);
  // DisplayPasskey é fire-and-forget: não há resposta D-Bus para devolver
  bool semResposta(BluetoothPairingKind tipo);

  std::int64_t limiteMs(BluetoothPairingKind tipo);
  bool preso(BluetoothPairingKind tipo, std::int64_t idadeMs);

  // O agente guarda um pedido por vez. Um pedido novo entra no lugar do antigo quando o antigo não pode mais
  // andar: não tem resposta, está preso, ou é do mesmo aparelho (nova tentativa de pareamento).
  bool podeSubstituir(BluetoothPairingKind tipo, std::int64_t idadeMs, bool mesmoAparelho);

  // UUID de teclado/mouse (HID clássico 1124 e HID sobre GATT 1812), nas formas curta e longa
  bool servicoDeEntrada(const std::string& uuid);
  bool aparelhoDeEntrada(BluetoothDeviceKind tipo);

  enum class Acao : std::uint8_t {
    Mostrar,        // aparece na Central, a pessoa decide
    AceitarSozinho, // teclado/mouse já conhecido religando: aceita sem perguntar
    Descartar,      // preso, ou já resolvido (aparelho pareou): tira da tela
  };

  Acao decidir(const BluetoothPairingRequest& pedido, const BluetoothDeviceInfo* aparelho, std::int64_t idadeMs);

  // o que a Central desenha
  struct Descricao {
    std::string titulo;
    std::string detalhe;
    std::string codigo;        // grande, vazio se não há
    bool campo = false;        // pede digitação
    bool numerico = false;     // o campo só aceita dígitos
    std::string aceitar;       // vazio = sem botão de aceitar
    std::string rejeitar;      // vazio = sem botão de recusar
    bool confiar = false;      // botão "Confiar e permitir"
  };

  Descricao descrever(const BluetoothPairingRequest& pedido, const std::string& nomeDoAparelho);

  // seis dígitos com zero à esquerda: 4217 vira "004217"
  std::string formatarCodigo(std::uint32_t passkey);

  // "/org/bluez/hci0/dev_AA_BB_CC_01_02_03" vira "AA:BB:CC:01:02:03"; vazio se o caminho não é de aparelho
  std::string enderecoDoCaminho(const std::string& caminho);

  // passkey digitada: só dígitos, 0 a 999999; nada além disso
  std::optional<std::uint32_t> lerPasskey(const std::string& texto);
  // PIN digitado: 1 a 16 caracteres sem espaço nas pontas (limite do BlueZ)
  std::optional<std::string> lerPin(const std::string& texto);

} // namespace bluetooth_pedido
