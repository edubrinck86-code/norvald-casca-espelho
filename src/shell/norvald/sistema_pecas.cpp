#include "shell/norvald/sistema_pecas.h"

#include "dbus/bluetooth/bluetooth_service.h"
#include "dbus/network/inetwork_service.h"
#include "ipc/ipc_service.h"
#include "pipewire/pipewire_service.h"
#include "shell/norvald/acabamento.h"
#include "shell/norvald/botao_cobre.h"
#include "shell/norvald/efeito_toque.h"
#include "shell/norvald/listas_conexao.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/norvald/rede_formulario.h"
#include "shell/norvald/som_aparelhos.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"
#include "ui/controls/slider.h"

#include <utility>

namespace e = norvald::estilo;

namespace norvald::sistema {

  namespace {
    void atualizar(const std::string& painel) { PanelManager::instance().refreshPanel(painel); }

    void abrirSecao(IpcService* ipc, const std::string& painel, const std::string& secao) {
      PanelManager::instance().closePanelById(painel);
      if (ipc != nullptr) {
        (void)ipc->execute("panel-open central " + secao);
      }
    }
  } // namespace

  std::vector<Item> itensDeRede(const ControlCenterServices& svc, const std::string& painel) {
    std::vector<Item> itens;
    auto* net = svc.network;
    if (net == nullptr) {
      return itens;
    }
    if (!net->state().wirelessEnabled) {
      itens.push_back({.nome = "Wi-Fi desligado", .sub = "ligue para ver as redes", .glyph = "wifi-off"});
      return itens;
    }
    for (const auto& ap : redeLista(*net)) {
      const bool salva = net->hasSavedConnection(ap.ssid);
      const bool precisaSenha = !ap.active && !salva && ap.requiresCredentials();
      Item it{.nome = ap.ssid,
              .sub = ap.active ? "conectada" : salva ? "salva" : precisaSenha ? "pede senha" : "aberta",
              .glyph = "wifi"};
      if (ap.active) {
        it.botao = "Desconectar";
        it.acao = [net, painel] {
          net->disconnect();
          atualizar(painel);
        };
      } else if (precisaSenha) {
        // a senha se digita nas Configurações (aqui não há campo de texto)
        it.botao = "Senha…";
        it.acao = [ipc = svc.ipc, painel, ssid = ap.ssid] {
          RedeFormulario::pedirAlvo(ssid); // abre no campo da rede certa
          abrirSecao(ipc, painel, "network");
        };
      } else {
        it.botao = "Conectar";
        it.principal = true;
        it.acao = [net, ap, painel] {
          (void)net->activateAccessPoint(ap);
          atualizar(painel);
        };
      }
      itens.push_back(std::move(it));
    }
    if (itens.empty()) {
      itens.push_back({.nome = net->state().scanning ? "Procurando redes…" : "Nenhuma rede por perto", .glyph = "wifi"});
    }
    return itens;
  }

  std::vector<Item> itensDeBluetooth(const ControlCenterServices& svc, const std::string& painel) {
    std::vector<Item> itens;
    auto* bt = svc.bluetooth;
    if (bt == nullptr) {
      return itens;
    }
    if (!bt->state().powered) {
      itens.push_back({.nome = "Bluetooth desligado", .sub = "ligue para ver os aparelhos", .glyph = "bluetooth-off"});
      return itens;
    }
    for (const auto& d : bluetoothLista(bt->devices())) {
      Item it{.nome = d.alias, .sub = bluetoothSub(d), .glyph = "bluetooth"};
      if (!d.connecting) {
        it.botao = d.connected ? "Desconectar" : d.paired ? "Conectar" : "Parear";
        it.principal = !d.connected;
        it.acao = [bt, caminho = d.path, conectado = d.connected, pareado = d.paired, painel] {
          if (conectado) (void)bt->disconnectDevice(caminho);
          else if (pareado) (void)bt->connect(caminho);
          else (void)bt->pair(caminho);
          atualizar(painel);
        };
      }
      itens.push_back(std::move(it));
    }
    if (itens.empty()) {
      itens.push_back({.nome = "Nenhum aparelho", .sub = "Mais opções › Procurar", .glyph = "bluetooth"});
    }
    return itens;
  }

  std::vector<Item> itensDeSaida(const ControlCenterServices& svc, const std::string& painel) {
    std::vector<Item> itens;
    auto* audio = svc.audio;
    if (audio == nullptr) {
      return itens;
    }
    const auto saidas = SomAparelhos::montar(audio->state().sinks);
    for (std::size_t i = 0; i < saidas.ids.size(); ++i) {
      const bool emUso = i == saidas.atual;
      Item it{.nome = saidas.nomes[i], .sub = emUso ? "em uso" : "", .glyph = emUso ? "volume" : "volume-2"};
      if (!emUso) {
        it.botao = "Usar";
        it.principal = true;
        it.acao = [audio, id = saidas.ids[i], painel] {
          audio->setDefaultSink(id);
          atualizar(painel);
        };
      }
      itens.push_back(std::move(it));
    }
    if (itens.empty()) {
      itens.push_back({.nome = "Nenhuma saída de som", .glyph = "volume-off"});
    }
    return itens;
  }

  std::string assinatura(const std::vector<Item>& itens) {
    std::string r;
    for (const auto& it : itens) {
      r += "|" + it.nome + "/" + it.sub + "/" + it.botao;
    }
    return r;
  }

  void montarLista(Flex& lista, std::vector<Item> itens, const ControlCenterServices& svc, const std::string& painel,
                   const std::string& secao, float s, std::function<AnimationManager*()> anim) {
    lista.clearChildren();
    for (auto& it : itens) {
      auto l = ui::row({.align = FlexAlign::Center, .gap = e::e3 * s, .paddingV = e::e2 * s, .paddingH = e::e2 * s},
                       ui::glyph({.glyph = it.glyph, .glyphSize = e::iBotao * s, .color = e::tinta2()}));
      auto texto = ui::column({.align = FlexAlign::Start, .gap = 0.0F, .flexGrow = 1.0F},
                              ui::label({.text = it.nome, .fontSize = e::tCorpo * s, .color = e::tinta(), .maxLines = 1}));
      if (!it.sub.empty()) {
        texto->addChild(ui::label({.text = it.sub, .fontSize = e::tLegenda * s, .color = e::tinta3(), .maxLines = 1}));
      }
      l->addChild(std::move(texto));
      if (!it.botao.empty()) {
        auto alvo = std::make_shared<Button*>(nullptr); // o botão se conhece só depois de nascer
        auto b = ui::button({.text = it.botao, .fontSize = e::tLegenda * s,
                             .customPalette = norvald::efeito::paletaBotao(it.principal), .paddingV = e::e2 * s,
                             .paddingH = e::e3 * s, .radius = 10 * s,
                             .onClick = [anim, acao = it.acao, principal = it.principal, alvo] {
                               if (principal) {
                                 norvald::efeito::concluir(anim(), *alvo); // cobre → verde-escuro ao concluir
                               }
                               if (acao) {
                                 acao();
                               }
                             }});
        *alvo = b.get();
        norvald::efeito::prepararBotao(anim, *b);
        l->addChild(std::move(b));
      }
      lista.addChild(std::move(l));
    }
    // rodapé: o resto (senha nova, esquecer rede, procurar aparelhos) fica nas Configurações
    lista.addChild(ui::button({.text = "Mais opções", .fontSize = e::tLegenda * s, .contentAlign = ButtonContentAlign::Start,
                               .customPalette = norvald::paletas::icone(), .paddingV = e::e2 * s, .paddingH = e::e2 * s,
                               .onClick = [ipc = svc.ipc, painel, secao] { abrirSecao(ipc, painel, secao); }}));
  }

  std::unique_ptr<Flex> deslizante(const char* glyph, const char* titulo, Glyph** icone, Slider** slider, float s,
                                   std::function<void(double)> aoMudar, double maximo) {
    return ui::row(
        {.align = FlexAlign::Center, .gap = e::e3 * s, .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s, .fill = e::cartao(),
         .radius = e::raioCartao * s, .border = e::linha(), .borderWidth = 1.0F},
        ui::row(
            {.align = FlexAlign::Center, .justify = FlexJustify::Center, .fill = e::quadro(), .radius = e::raioQuadro * s,
             .width = e::ladoQuadro * s, .height = e::ladoQuadro * s},
            ui::glyph({.out = icone, .glyph = glyph, .glyphSize = e::iBotao * s, .color = e::tinta()})
        ),
        ui::column(
            // 14/12: Stretch põe o rótulo à esquerda e a barra na largura toda, como no protótipo (estava centralizado)
            {.align = FlexAlign::Stretch, .gap = e::e1 * s, .flexGrow = 1.0F},
            ui::label({.text = titulo, .fontSize = e::tSubtitulo * s, .fontWeight = FontWeight::SemiBold, .color = e::tinta()}),
            ui::slider(
                {.out = slider, .minValue = 0.0, .maxValue = maximo, .step = 1.0, .trackHeight = 4 * s,
                 .thumbSize = 15 * s, .onValueChanged = std::move(aoMudar),
                 .configure = [](Slider& sl) {
                   const Color cheio = norvald::acabamento::verdeFosco();
                   sl.setColors(e::porModoCor(e::rgb(0xe2eeda, 0.22F), e::rgb(e::kLinhaClara, 0.22F)), cheio, lerpColor(cheio, rgba(1.0F, 1.0F, 1.0F, 1.0F), 0.18F));
                 }}
            )
        )
    );
  }

} // namespace norvald::sistema
