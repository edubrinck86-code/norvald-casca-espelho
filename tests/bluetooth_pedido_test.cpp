// 20/12/2026: regras dos pedidos do agente BlueZ e a lista completa da página Bluetooth.
#include "dbus/bluetooth/bluetooth_pedido.h"
#include "shell/norvald/bluetooth_lista_completa.h"
#include "tests/test_check.h"

namespace bp = bluetooth_pedido;

namespace {

  BluetoothDeviceInfo aparelho(const std::string& alias, bool pareado, bool conectado = false) {
    BluetoothDeviceInfo d;
    d.path = "/org/bluez/hci0/dev_" + alias;
    d.alias = alias;
    d.address = "AA:BB:CC:DD:EE:FF";
    d.paired = pareado;
    d.connected = conectado;
    return d;
  }

  BluetoothPairingRequest pedido(BluetoothPairingKind tipo, const std::string& caminho = "/org/bluez/hci0/dev_X") {
    BluetoothPairingRequest r;
    r.kind = tipo;
    r.devicePath = caminho;
    return r;
  }

} // namespace

int main() {
  using K = BluetoothPairingKind;

  // pedido preso cede o lugar; o que espera resposta só depois do prazo, a menos que seja outro pedido do mesmo aparelho
  TEST_CHECK(bp::podeSubstituir(K::DisplayPasskey, 0, false));
  TEST_CHECK(!bp::podeSubstituir(K::Confirm, 1000, false));
  TEST_CHECK(bp::podeSubstituir(K::Confirm, 1000, true));
  TEST_CHECK(bp::podeSubstituir(K::Confirm, bp::kLimiteComRespostaMs, false));
  TEST_CHECK(!bp::podeSubstituir(K::PinCode, bp::kLimiteComRespostaMs - 1, false));
  TEST_CHECK(bp::podeSubstituir(K::None, 0, false));
  TEST_CHECK(bp::preso(K::DisplayPinCode, bp::kLimiteExibicaoMs));
  TEST_CHECK(!bp::preso(K::DisplayPinCode, bp::kLimiteExibicaoMs - 1));
  TEST_CHECK(!bp::preso(K::None, 1'000'000));

  // teclado conhecido religando: aceita sozinho; desconhecido ou fone: pergunta
  auto teclado = aparelho("K380s", true);
  teclado.kind = BluetoothDeviceKind::Keyboard;
  teclado.trusted = true;
  auto servico = pedido(K::AuthorizeService);
  servico.uuid = "00001812-0000-1000-8000-00805f9b34fb";
  TEST_CHECK(bp::decidir(servico, &teclado, 0) == bp::Acao::AceitarSozinho);
  teclado.trusted = false;
  TEST_CHECK(bp::decidir(servico, &teclado, 0) == bp::Acao::AceitarSozinho); // pareado conta
  teclado.paired = false;
  TEST_CHECK(bp::decidir(servico, &teclado, 0) == bp::Acao::Mostrar);
  TEST_CHECK(bp::decidir(servico, nullptr, 0) == bp::Acao::Mostrar);
  auto fone = aparelho("Fone", true);
  fone.kind = BluetoothDeviceKind::Headphones;
  fone.trusted = true;
  servico.uuid = "0000110b-0000-1000-8000-00805f9b34fb";
  TEST_CHECK(bp::decidir(servico, &fone, 0) == bp::Acao::Mostrar);
  // tipo desconhecido, mas o serviço é HID e o aparelho já é pareado
  auto mouse = aparelho("M650", true);
  servico.uuid = "00001124-0000-1000-8000-00805f9b34fb";
  TEST_CHECK(bp::decidir(servico, &mouse, 0) == bp::Acao::AceitarSozinho);
  // confirmação de código nunca é aceita sozinha
  teclado.paired = true;
  teclado.trusted = true;
  TEST_CHECK(bp::decidir(pedido(K::Confirm), &teclado, 0) == bp::Acao::Mostrar);

  // código na tela de aparelho que já pareou, ou pedido preso: descarta
  TEST_CHECK(bp::decidir(pedido(K::DisplayPasskey), &teclado, 0) == bp::Acao::Descartar);
  TEST_CHECK(bp::decidir(pedido(K::Confirm), nullptr, bp::kLimiteComRespostaMs) == bp::Acao::Descartar);
  TEST_CHECK(bp::decidir(pedido(K::None), nullptr, 0) == bp::Acao::Descartar);

  // textos
  BluetoothPairingRequest p = pedido(K::DisplayPasskey);
  p.passkey = 4217;
  p.entered = 2;
  auto d = bp::descrever(p, "K380s");
  TEST_CHECK(d.codigo == "004217");
  TEST_CHECK(d.aceitar.empty() && !d.rejeitar.empty());
  TEST_CHECK(d.titulo.find("K380s") != std::string::npos);
  TEST_CHECK(d.detalhe.find("2 de 6") != std::string::npos);
  d = bp::descrever(pedido(K::Passkey), "");
  TEST_CHECK(d.campo && d.numerico && d.titulo.starts_with("O aparelho"));
  d = bp::descrever(pedido(K::PinCode), "Teclado");
  TEST_CHECK(d.campo && !d.numerico);
  d = bp::descrever(pedido(K::AuthorizeService), "Fone");
  TEST_CHECK(d.confiar && !d.aceitar.empty());
  d = bp::descrever(pedido(K::Confirm), "Teclado");
  TEST_CHECK(d.aceitar == "Sim, é o mesmo" && d.rejeitar == "Não");

  // entrada digitada
  TEST_CHECK(bp::lerPasskey("123456") == std::optional<std::uint32_t>{123456});
  TEST_CHECK(bp::lerPasskey(" 007 ") == std::optional<std::uint32_t>{7});
  TEST_CHECK(!bp::lerPasskey("1234567").has_value());
  TEST_CHECK(!bp::lerPasskey("12a4").has_value());
  TEST_CHECK(!bp::lerPasskey("").has_value());
  TEST_CHECK(!bp::lerPasskey("-1").has_value());
  TEST_CHECK(bp::lerPin(" 0000 ") == std::optional<std::string>{"0000"});
  TEST_CHECK(!bp::lerPin("   ").has_value());
  TEST_CHECK(!bp::lerPin("12345678901234567").has_value());
  TEST_CHECK(bp::enderecoDoCaminho("/org/bluez/hci0/dev_AA_BB_CC_01_02_03") == "AA:BB:CC:01:02:03");
  TEST_CHECK(bp::enderecoDoCaminho("/org/bluez/hci0").empty());

  // lista completa: sem corte em 8, pareados primeiro, sem nome fora
  std::vector<BluetoothDeviceInfo> todos;
  for (int i = 0; i < 12; ++i) {
    auto x = aparelho("Perto" + std::string(1, static_cast<char>('A' + i)), false);
    x.address = "11:22:33:44:55:" + std::to_string(10 + i);
    todos.push_back(x);
  }
  auto semNome = aparelho("11-22-33-44-55-99", false);
  semNome.address = "11:22:33:44:55:99";
  todos.push_back(semNome);
  auto longe = aparelho("Longe", false);
  longe.hasRssi = true;
  longe.rssi = -90;
  auto colado = aparelho("Colado", false);
  colado.hasRssi = true;
  colado.rssi = -40;
  todos.push_back(longe);
  todos.push_back(colado);
  todos.push_back(aparelho("Zeta", true));
  todos.push_back(aparelho("Alfa", true));
  todos.push_back(aparelho("Mouse", true, true));
  const auto lista = norvald::bluetoothListaCompleta(todos);
  TEST_CHECK(lista.pareados.size() == 3);
  TEST_CHECK(lista.pareados[0].alias == "Mouse"); // conectado primeiro
  TEST_CHECK(lista.pareados[1].alias == "Alfa" && lista.pareados[2].alias == "Zeta");
  TEST_CHECK(lista.descobertos.size() == 14); // 12 + Longe + Colado, sem o sem nome
  TEST_CHECK(lista.descobertos[0].alias == "Colado" && lista.descobertos[1].alias == "Longe");
  TEST_CHECK(!norvald::bluetoothTemNome(semNome));
  TEST_CHECK(norvald::bluetoothTemNome(longe));
  // pareado sem nome continua na lista, pelo endereço
  auto pSem = semNome;
  pSem.paired = true;
  TEST_CHECK(norvald::bluetoothListaCompleta({pSem}).pareados.size() == 1);
  TEST_CHECK(norvald::bluetoothRotulo(pSem) == "11:22:33:44:55:99");
  return 0;
}
