#include "dbus/bluetooth/bluetooth_pedido.h"

#include "dbus/bluetooth/bluetooth_uuid_names.h"

#include <algorithm>
#include <cctype>

namespace bluetooth_pedido {

  namespace {

    std::string minusculas(std::string s) {
      std::ranges::transform(s, s.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
      return s;
    }

    std::string aparar(const std::string& s) {
      const auto ini = s.find_first_not_of(" \t\r\n");
      if (ini == std::string::npos) {
        return {};
      }
      return s.substr(ini, s.find_last_not_of(" \t\r\n") - ini + 1);
    }

  } // namespace

  bool ehExibicao(BluetoothPairingKind tipo) {
    return tipo == BluetoothPairingKind::DisplayPasskey || tipo == BluetoothPairingKind::DisplayPinCode;
  }

  bool semResposta(BluetoothPairingKind tipo) { return tipo == BluetoothPairingKind::DisplayPasskey; }

  std::int64_t limiteMs(BluetoothPairingKind tipo) { return ehExibicao(tipo) ? kLimiteExibicaoMs : kLimiteComRespostaMs; }

  bool preso(BluetoothPairingKind tipo, std::int64_t idadeMs) {
    return tipo != BluetoothPairingKind::None && idadeMs >= limiteMs(tipo);
  }

  bool podeSubstituir(BluetoothPairingKind tipo, std::int64_t idadeMs, bool mesmoAparelho) {
    return tipo == BluetoothPairingKind::None || semResposta(tipo) || mesmoAparelho || preso(tipo, idadeMs);
  }

  bool servicoDeEntrada(const std::string& uuid) {
    const std::string u = minusculas(uuid);
    return u == "1124" || u == "1812" || u.starts_with("00001124-") || u.starts_with("00001812-");
  }

  bool aparelhoDeEntrada(BluetoothDeviceKind tipo) {
    return tipo == BluetoothDeviceKind::Keyboard || tipo == BluetoothDeviceKind::Mouse ||
           tipo == BluetoothDeviceKind::Gamepad;
  }

  Acao decidir(const BluetoothPairingRequest& pedido, const BluetoothDeviceInfo* aparelho, std::int64_t idadeMs) {
    if (pedido.kind == BluetoothPairingKind::None || preso(pedido.kind, idadeMs)) {
      return Acao::Descartar;
    }
    // o aparelho já pareou: o código mostrado cumpriu o papel
    if (ehExibicao(pedido.kind) && aparelho != nullptr && aparelho->paired) {
      return Acao::Descartar;
    }
    // Teclado ou mouse que já conhecemos e só está religando. Perguntar de novo a cada queda é o que fazia o
    // K380s e o M650 "emparelharem e caírem".
    if (pedido.kind == BluetoothPairingKind::AuthorizeService && aparelho != nullptr &&
        (aparelho->trusted || aparelho->paired) &&
        (aparelhoDeEntrada(aparelho->kind) || servicoDeEntrada(pedido.uuid))) {
      return Acao::AceitarSozinho;
    }
    return Acao::Mostrar;
  }

  std::string formatarCodigo(std::uint32_t passkey) {
    std::string s = std::to_string(passkey % 1'000'000U);
    s.insert(0, 6 - s.size(), '0');
    return s;
  }

  Descricao descrever(const BluetoothPairingRequest& pedido, const std::string& nomeDoAparelho) {
    const std::string nome = nomeDoAparelho.empty() ? "O aparelho" : nomeDoAparelho;
    Descricao d;
    switch (pedido.kind) {
    case BluetoothPairingKind::PinCode:
      d.titulo = nome + " pede um PIN";
      d.detalhe = "Digite o PIN do manual do aparelho (geralmente 0000 ou 1234).";
      d.campo = true;
      d.aceitar = "Enviar";
      d.rejeitar = "Cancelar";
      break;
    case BluetoothPairingKind::Passkey:
      d.titulo = nome + " pede uma senha numérica";
      d.detalhe = "Digite o número de até 6 dígitos que o aparelho mostra.";
      d.campo = true;
      d.numerico = true;
      d.aceitar = "Enviar";
      d.rejeitar = "Cancelar";
      break;
    case BluetoothPairingKind::DisplayPinCode:
      d.titulo = "Digite este PIN em " + nome;
      d.detalhe = "Digite no aparelho e aperte Enter nele.";
      d.codigo = pedido.pin;
      d.aceitar = "Entendi";
      d.rejeitar = "Cancelar";
      break;
    case BluetoothPairingKind::DisplayPasskey:
      d.titulo = "Digite este código em " + nome;
      d.detalhe = pedido.entered > 0 ? std::to_string(pedido.entered) + " de 6 dígitos digitados"
                                     : "Digite no aparelho e aperte Enter nele.";
      d.codigo = formatarCodigo(pedido.passkey);
      d.rejeitar = "Cancelar";
      break;
    case BluetoothPairingKind::Confirm:
      d.titulo = "Parear com " + nome;
      d.detalhe = "O código no aparelho é o mesmo?";
      d.codigo = formatarCodigo(pedido.passkey);
      d.aceitar = "Sim, é o mesmo";
      d.rejeitar = "Não";
      break;
    case BluetoothPairingKind::Authorize:
      d.titulo = nome + " quer parear com este computador";
      d.detalhe = "Permitir o pareamento?";
      d.aceitar = "Permitir";
      d.rejeitar = "Recusar";
      break;
    case BluetoothPairingKind::AuthorizeService: {
      const std::string servico = bluetoothServiceLabel(pedido.uuid);
      d.titulo = nome + " quer usar um serviço";
      d.detalhe = servico.empty() ? "Permitir o acesso?" : "Serviço: " + servico + ". Permitir o acesso?";
      d.aceitar = "Permitir";
      d.confiar = true;
      d.rejeitar = "Recusar";
      break;
    }
    case BluetoothPairingKind::None:
      break;
    }
    return d;
  }

  std::string enderecoDoCaminho(const std::string& caminho) {
    const auto pos = caminho.rfind("/dev_");
    if (pos == std::string::npos) {
      return {};
    }
    std::string e = caminho.substr(pos + 5);
    std::ranges::replace(e, '_', ':');
    return e;
  }

  std::optional<std::uint32_t> lerPasskey(const std::string& texto) {
    const std::string t = aparar(texto);
    if (t.empty() || t.size() > 6 || !std::ranges::all_of(t, [](unsigned char c) { return std::isdigit(c) != 0; })) {
      return std::nullopt;
    }
    return static_cast<std::uint32_t>(std::stoul(t));
  }

  std::optional<std::string> lerPin(const std::string& texto) {
    std::string t = aparar(texto);
    if (t.empty() || t.size() > 16) {
      return std::nullopt;
    }
    return t;
  }

} // namespace bluetooth_pedido
