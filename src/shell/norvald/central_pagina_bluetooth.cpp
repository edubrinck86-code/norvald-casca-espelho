// Norvald OS (20/12/2026): Configurações › Bluetooth, reescrita. Os pedidos do agente BlueZ (PIN, passkey, confirmação,
// autorização) aparecem aqui, em cima da lista, em vez de abrir o painel antigo da Noctalia (application_services.cpp
// chamava togglePanel("control-center")). A lista não corta mais em 8; aparelho pareado pode ser esquecido.
// As regras (o que aceitar sozinho, o que expira, o texto de cada pedido) estão em dbus/bluetooth/bluetooth_pedido.h.

#include "dbus/bluetooth/bluetooth_agent.h"
#include "dbus/bluetooth/bluetooth_pedido.h"
#include "shell/norvald/bluetooth_lista_completa.h"
#include "shell/norvald/central_panel.h"
#include "shell/norvald/listas_conexao.h"
#include "shell/norvald/central_estilo.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/norvald/padroes.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"
#include "ui/controls/input.h"
#include "ui/controls/toggle.h"

#include <algorithm>
#include <chrono>
#include <functional>
#include <memory>
#include <string>

namespace e = norvald::estilo;
namespace bp = bluetooth_pedido;

namespace {

  // Há uma Central só; o que sobrevive ao redesenho da página (a página é refeita a cada ação) fica aqui.
  struct EstadoBluetooth {
    std::string texto;          // o que foi digitado no campo do pedido
    std::string aviso;          // "Só números, até 6 dígitos."
    std::string esquecer;       // caminho do aparelho que espera o segundo clique
    std::function<void()> tick; // confere o pedido enquanto ele está na tela
  };
  EstadoBluetooth g;

  void juntar(Flex& cartao, std::unique_ptr<Flex> l) {
    if (!cartao.children().empty()) {
      cartao.addChild(ui::separator({.color = norvald::central::linhaV4(), .thickness = 1.0F, .spacing = 0.0F}));
    }
    cartao.addChild(std::move(l));
  }

  std::unique_ptr<Button> botao(const std::string& texto, bool principal, float s, bool ativo,
                                std::function<void()> aoClicar) {
    return ui::button({.text = texto, .fontSize = e::tLegenda * s, .enabled = ativo,
                       .customPalette = norvald::central::botao(principal), .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s,
                       .radius = norvald::central::kRaioLinha * s, .onClick = std::move(aoClicar)});
  }

  const BluetoothDeviceInfo* achar(const BluetoothService* bt, const std::string& caminho) {
    if (bt == nullptr) {
      return nullptr;
    }
    const auto& todos = bt->devices();
    const auto it = std::ranges::find(todos, caminho, &BluetoothDeviceInfo::path);
    return it == todos.end() ? nullptr : &*it;
  }

  // muda quando o pedido muda (outro tipo, outro aparelho, mais um dígito digitado)
  std::string assinatura(const BluetoothPairingRequest& r) {
    return std::to_string(static_cast<int>(r.kind)) + "|" + r.devicePath + "|" + std::to_string(r.entered) + "|" +
           std::to_string(r.passkey);
  }

} // namespace

void NorvaldCentralPanel::paginaBluetooth(Flex& c) {
  const float s = contentScale();
  BluetoothService* bt = m_svc.bluetooth;
  BluetoothAgent* agente = m_svc.bluetoothAgent;
  const bool presente = bt != nullptr && bt->state().adapterPresent;
  const bool ligado = presente && bt->state().powered;
  g.tick = nullptr;
  c.addChild(titulo("Bluetooth", !presente ? "Sem adaptador Bluetooth"
                                 : ligado ? "Ligado e visível para os seus aparelhos"
                                          : "Desligado"));

  const auto depois = [this](int ms = 1500) {
    m_depoisDaAcao.start(std::chrono::milliseconds(ms), [this] {
      if (m_raiz != nullptr && m_secao == "bluetooth") {
        m_paginaSuja = true;
        PanelManager::instance().refreshPanel("central");
      }
    });
  };

  // ---- pedido do agente BlueZ ----
  // O pedido preso cede o lugar (expireIfStuck); o que o aparelho conhecido pede de novo é aceito sem perguntar.
  Input* campo = nullptr;
  bool mostrouPedido = false;
  if (agente != nullptr) {
    agente->expireIfStuck();
  }
  if (agente != nullptr && agente->hasPendingRequest()) {
    const BluetoothPairingRequest pedido = agente->pendingRequest();
    const BluetoothDeviceInfo* ap = achar(bt, pedido.devicePath);
    switch (bp::decidir(pedido, ap, agente->pendingAgeMs())) {
    case bp::Acao::AceitarSozinho:
      agente->acceptConfirm();
      break;
    case bp::Acao::Descartar:
      if (bp::ehExibicao(pedido.kind)) {
        agente->acceptConfirm(); // o aparelho já pareou; o DisplayPinCode quer um "ok" de volta
      } else {
        agente->cancelPending();
      }
      break;
    case bp::Acao::Mostrar:
      mostrouPedido = true;
      break;
    }

    if (mostrouPedido) {
      std::string nome = ap != nullptr ? norvald::bluetoothRotulo(*ap) : bp::enderecoDoCaminho(pedido.devicePath);
      const auto d = bp::descrever(pedido, nome);
      const std::string caminho = pedido.devicePath;
      const auto tipo = pedido.kind;

      auto k = cartao();
      auto col = ui::column({.align = FlexAlign::Start, .gap = e::rGrupo * s, .paddingV = e::rBloco * s, .paddingH = 0.0F});
      col->addChild(ui::label({.text = d.titulo, .fontSize = e::tSubtitulo * s, .fontWeight = FontWeight::SemiBold,
                               .color = e::tinta()}));
      if (!d.detalhe.empty()) {
        col->addChild(ui::label({.text = d.detalhe, .fontSize = e::tCorpo * s, .color = norvald::central::terciario()}));
      }
      if (!d.codigo.empty()) {
        col->addChild(ui::label({.text = d.codigo, .fontSize = e::tDisplay * s, .fontFamily = std::string(norvald::central::kSerifa),
                                 .color = norvald::central::cobreA()}));
      }

      // envia o que foi digitado; texto inválido fica na tela com o aviso
      const auto enviar = [this, agente, tipo, depois](const std::string& texto) {
        if (tipo == BluetoothPairingKind::Passkey) {
          const auto v = bp::lerPasskey(texto);
          if (!v) {
            g.aviso = "Só números, até 6 dígitos.";
            depois(50);
            return;
          }
          agente->submitPasskey(*v);
        } else {
          const auto v = bp::lerPin(texto);
          if (!v) {
            g.aviso = "O PIN tem de 1 a 16 caracteres.";
            depois(50);
            return;
          }
          agente->submitPin(*v);
        }
        g.texto.clear();
        g.aviso.clear();
        depois(300);
      };

      if (d.campo) {
        col->addChild(ui::row(
            {.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = e::rColado * s, .paddingH = e::rBloco * s,
             .radius = 999.0F, .border = norvald::central::linhaV4(), .borderWidth = 1.0F},
            ui::input({.out = &campo, .value = g.texto, .placeholder = d.numerico ? "Código" : "PIN",
                       .fontSize = e::tCorpo * s, .controlHeight = 30 * s, .horizontalPadding = 0.0F,
                       .clearButtonEnabled = false, .frameVisible = false, .flexGrow = 1.0F,
                       .onChange = [](const std::string& t) { g.texto = t; }, .onSubmit = enviar})));
        if (!g.aviso.empty()) {
          col->addChild(ui::label({.text = g.aviso, .fontSize = e::tLegenda * s, .color = e::ambar()}));
        }
      }

      auto botoes = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = e::rColado * s});
      if (!d.aceitar.empty()) {
        botoes->addChild(botao(d.aceitar, true, s, true, [this, agente, d, tipo, enviar, depois] {
          if (d.campo) {
            enviar(g.texto);
            return;
          }
          agente->acceptConfirm();
          depois(300);
        }));
      }
      if (d.confiar) {
        // confiar o aparelho é o que faz o BlueZ parar de perguntar a cada conexão
        botoes->addChild(botao("Confiar e permitir", false, s, true, [this, agente, bt, caminho, depois] {
          if (bt != nullptr) {
            bt->setTrusted(caminho, true);
          }
          agente->acceptConfirm();
          depois(300);
        }));
      }
      if (!d.rejeitar.empty()) {
        botoes->addChild(botao(d.rejeitar, false, s, true, [this, agente, depois] {
          g.texto.clear();
          g.aviso.clear();
          agente->rejectConfirm();
          depois(300);
        }));
      }
      col->addChild(std::move(botoes));
      k->addChild(std::move(col));
      c.addChild(std::move(k));

      // Enquanto o pedido está na tela, confere a cada segundo se ele mudou, foi cancelado pelo BlueZ ou expirou.
      // Com o campo aberto só refaz a página quando algo mudou, para não tirar o que a pessoa está digitando.
      const std::string sig = assinatura(pedido);
      const bool comCampo = d.campo;
      g.tick = [this, agente, sig, comCampo] {
        if (m_raiz == nullptr || m_secao != "bluetooth") {
          return;
        }
        if (agente != nullptr) {
          agente->expireIfStuck();
        }
        const bool mudou = agente == nullptr || !agente->hasPendingRequest() ||
                           assinatura(agente->pendingRequest()) != sig;
        if (mudou || !comCampo) {
          m_paginaSuja = true;
          PanelManager::instance().refreshPanel("central");
          return;
        }
        const auto proximo = g.tick; // a cópia vive até o timer disparar de novo
        m_depoisDaAcao.start(std::chrono::seconds(1), proximo);
      };
      m_depoisDaAcao.start(std::chrono::seconds(1), g.tick);
    }
  }
  if (!mostrouPedido) {
    g.texto.clear();
    g.aviso.clear();
  }

  // ---- alternador ----
  auto k = cartao();
  auto l = linha("Bluetooth", bt != nullptr && bt->state().rfkillSoftBlocked ? "Bloqueado pelo sistema (rfkill)"
                                                                           : "Fones, teclados e o celular");
  l->addChild(ui::toggle({.checked = ligado, .toggleSize = ToggleSize::Small, .onChange = [this, depois](bool on) {
    if (m_svc.bluetooth != nullptr) {
      m_svc.bluetooth->setPowered(on);
    }
    depois();
  }}));
  juntar(*k, std::move(l));
  c.addChild(std::move(k));

  if (!ligado) {
    return;
  }

  const auto lista = norvald::bluetoothListaCompleta(bt->devices());
  if (g.esquecer.empty() == false &&
      std::ranges::none_of(lista.pareados, [](const BluetoothDeviceInfo& d) { return d.path == g.esquecer; })) {
    g.esquecer.clear();
  }

  // ---- pareados ----
  c.addChild(norvald::central::rotulo("Seus aparelhos", s));
  auto pareados = cartao();
  if (lista.pareados.empty()) {
    juntar(*pareados, linha("Nenhum aparelho pareado", "Procure abaixo, com o aparelho em modo de pareamento"));
  }
  for (const auto& d : lista.pareados) {
    // 22/12/2026: a bateria sai do texto ("bateria 20%") e vira medidor + %; o resto do subtítulo fica
    std::string sub = d.connecting ? "Conectando…" : d.connected ? "Conectado" : "Pareado";
    auto lr = linha(norvald::bluetoothRotulo(d), sub);
    if (d.hasBattery) {
      const float fr = std::clamp(static_cast<float>(d.batteryPercent) / 100.0F, 0.0F, 1.0F);
      lr->addChild(norvald::padroes::medidor(fr, 60 * s, s, norvald::padroes::tomDaFracao(fr)));
      lr->addChild(ui::label({.text = std::to_string(static_cast<int>(d.batteryPercent)) + "%", .fontSize = e::tLegenda * s,
                              .color = norvald::central::terciario()}));
    }
    const std::string caminho = d.path;
    const bool conectado = d.connected;
    lr->addChild(botao(conectado ? "Desconectar" : "Conectar", !conectado, s, !d.connecting, [this, caminho, conectado, depois] {
      if (m_svc.bluetooth != nullptr) {
        if (conectado) {
          (void)m_svc.bluetooth->disconnectDevice(caminho);
        } else {
          (void)m_svc.bluetooth->connect(caminho);
        }
      }
      depois();
    }));
    // esquecer apaga o pareamento: pede um segundo clique
    const bool confirma = g.esquecer == caminho;
    lr->addChild(botao(confirma ? "Esquecer mesmo?" : "Esquecer", false, s, true, [this, caminho, confirma, depois] {
      if (!confirma) {
        g.esquecer = caminho;
        depois(50);
        return;
      }
      g.esquecer.clear();
      if (m_svc.bluetooth != nullptr) {
        m_svc.bluetooth->forget(caminho);
      }
      depois();
    }));
    juntar(*pareados, std::move(lr));
  }
  c.addChild(std::move(pareados));

  // ---- por perto ----
  const bool buscando = bt->state().discovering;
  c.addChild(norvald::central::rotulo("Por perto", s));
  auto perto = cartao();
  for (const auto& d : lista.descobertos) {
    auto lr = linha(d.alias, norvald::bluetoothSub(d));
    const std::string caminho = d.path;
    lr->addChild(botao("Parear", true, s, !d.connecting, [this, caminho, depois] {
      if (m_svc.bluetooth != nullptr) {
        (void)m_svc.bluetooth->pair(caminho);
      }
      depois();
    }));
    juntar(*perto, std::move(lr));
  }
  auto procurar = linha("Procurar aparelhos", buscando ? "Procurando… " + std::to_string(lista.descobertos.size()) + " com nome"
                                                       : "Deixe o aparelho em modo de pareamento");
  procurar->addChild(botao(buscando ? "Parar" : "Procurar", false, s, true, [this, buscando, depois] {
    if (m_svc.bluetooth != nullptr) {
      if (buscando) {
        m_svc.bluetooth->stopDiscovery();
      } else {
        m_svc.bluetooth->startDiscovery();
      }
    }
    depois();
  }));
  juntar(*perto, std::move(procurar));
  c.addChild(std::move(perto));
}
