// Norvald OS (20/12/2026): Central › Rede, reescrita (frente F4 do lote 20/12). Antes: rede protegida e nova ficava sem
// botão, e o "Senha…" do painel rápido voltava à mesma página sem campo (B-central-hardware, achado 1). Agora:
// senha com mostrar/ocultar e erro visível, rede oculta, esquecer rede, e o pedido de senha do NetworkManager
// (secret agent) cai aqui também. O estado do formulário fica em RedeFormulario; a conferência de sucesso/falha em
// RedeTentativa; a rede oculta em RedeOculta.

#include "core/deferred_call.h"
#include "dbus/network/inetwork_service.h"
#include "shell/norvald/central_panel.h"
#include "shell/norvald/central_estilo.h"
#include "shell/norvald/norvald_estilo.h"
#include "dbus/network/network_display.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/norvald/padroes.h"
#include "shell/norvald/rede_lista.h"
#include "shell/norvald/rede_senha.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"
#include "ui/controls/button.h"
#include "ui/controls/flex.h"
#include "ui/controls/input.h"
#include "ui/controls/label.h"
#include "ui/controls/toggle.h"

#include <chrono>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace e = norvald::estilo;

namespace {

  using norvald::RedeModo;
  using norvald::SegurancaOculta;

  constexpr std::size_t kLinhasIniciais = 8;

  void juntar(Flex& cartao, std::unique_ptr<Flex> l) {
    if (!cartao.children().empty()) {
      cartao.addChild(ui::separator({.color = norvald::central::linhaV4(), .thickness = 1.0F, .spacing = 0.0F}));
    }
    cartao.addChild(std::move(l));
  }

  std::unique_ptr<Button>
  botao(const std::string& texto, bool principal, float s, std::function<void()> aoClicar, bool ativo = true) {
    return ui::button({.text = texto, .fontSize = e::tLegenda * s, .enabled = ativo, .customPalette = norvald::central::botao(principal),
                       .paddingV = e::rGrupo * s, .paddingH = e::rBloco * s, .radius = norvald::central::kRaioLinha * s, .onClick = std::move(aoClicar)});
  }

  std::unique_ptr<Toggle> chave(bool ligado, std::function<void(bool)> aoMudar) {
    return ui::toggle({.checked = ligado, .toggleSize = ToggleSize::Small, .onChange = std::move(aoMudar)});
  }

  // campo de senha com o olho de mostrar/ocultar; o olho age no campo sem reconstruir a página (não perde o foco)
  std::unique_ptr<Flex> campoSenha(
      float s, const std::string& valor, bool mostrar, bool invalido, std::function<void(const std::string&)> aoMudar,
      std::function<void()> aoEnviar, std::function<void(bool)> aoMostrar, Input** saida
  ) {
    auto campo = std::make_shared<Input*>(nullptr);
    auto olho = ui::button({.glyph = mostrar ? "eye-off" : "eye", .glyphSize = e::iBotao * s, .variant = ButtonVariant::Ghost,
                            .minWidth = 30 * s, .minHeight = 30 * s, .padding = e::rColado * s, .styleRadius = 8.0F,
                            .styleRadiusScale = s});
    Button* olhoPtr = olho.get();
    olhoPtr->setOnClick([campo, olhoPtr, aoMostrar] {
      if (*campo == nullptr) {
        return;
      }
      const bool agora = !(*campo)->passwordRevealed();
      (*campo)->setPasswordRevealed(agora);
      olhoPtr->setGlyph(agora ? "eye-off" : "eye");
      aoMostrar(agora);
    });
    auto in = ui::input({.out = campo.get(), .value = valor, .placeholder = "Senha", .fontSize = e::tCorpo * s,
                         .controlHeight = 32 * s, .passwordMode = true, .invalid = invalido, .flexGrow = 1.0F,
                         .onChange = std::move(aoMudar),
                         .onSubmit = [aoEnviar = std::move(aoEnviar)](const std::string&) { aoEnviar(); },
                         .configure = [mostrar](Input& i) { i.setPasswordRevealed(mostrar); }});
    if (saida != nullptr) {
      *saida = *campo;
    }
    return ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = e::rGrupo * s, .paddingH = 0.0F}, std::move(in),
                   std::move(olho));
  }

  std::unique_ptr<Flex> textoErro(const std::string& texto, float s) {
    return ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = e::rColado * s, .paddingH = 0.0F},
                   ui::glyph({.glyph = "alert-triangle", .glyphSize = e::iTexto * s, .color = e::erro()}),
                   ui::label({.text = texto, .fontSize = e::tLegenda * s, .color = e::cobre()}));
  }

} // namespace

// ── agente de segredos do NetworkManager ───────────────────────────────────

void NorvaldCentralPanel::redeRegistrarAgente() {
  if (m_svc.networkSecrets == nullptr) {
    return;
  }
  // este painel nasce depois do painel antigo (application_ui.cpp), então este callback é o que vale
  m_svc.networkSecrets->setRequestCallback(
      [this, vivo = std::weak_ptr<bool>(m_vivo)](const NetworkSecretAgent::SecretRequest& pedido) {
        const auto v = vivo.lock();
        if (v && *v) {
          redePedidoDoSistema(pedido);
        }
      });
}

void NorvaldCentralPanel::redeSoltarAgente() {
  if (m_svc.networkSecrets != nullptr) {
    m_svc.networkSecrets->setRequestCallback(nullptr);
    m_svc.networkSecrets->cancelSecret();
  }
}

void NorvaldCentralPanel::redePedidoDoSistema(const NetworkSecretAgent::SecretRequest& pedido) {
  // o NM pede a senha de novo da rede que acabamos de tentar com a senha do formulário: a senha estava errada
  if (!pedido.isVpn() && m_rede.tentativa.ativa() && pedido.ssid == m_rede.tentativa.ssid() &&
      m_rede.tentativa.senhaRecusada()) {
    if (m_svc.networkSecrets != nullptr) {
      m_svc.networkSecrets->cancelSecret();
    }
    redeConcluir(norvald::RedeTentativa::Fim::Falha);
    return;
  }
  // o formulário em uso vale mais que o pedido (igual ao painel antigo): o NM desiste e tenta de novo depois
  if (m_rede.modo() != RedeModo::Nenhum) {
    if (m_svc.networkSecrets != nullptr) {
      m_svc.networkSecrets->cancelSecret();
    }
    return;
  }
  m_rede.abrirSistema(pedido);
  m_secao = "network";
  m_navSuja = m_paginaSuja = true;
  PanelManager::instance().showPanel("central", PanelOpenRequest{.context = "network"});
}

// ── tentativa em andamento ─────────────────────────────────────────────────

void NorvaldCentralPanel::redeAtualizarDepois(int ms) {
  m_depoisDaAcao.start(std::chrono::milliseconds(ms), [this] {
    if (m_raiz != nullptr && m_secao == "network") {
      m_paginaSuja = true;
      PanelManager::instance().refreshPanel("central");
    }
  });
}

void NorvaldCentralPanel::redeConferirTentativa() {
  if (!m_rede.tentativa.ativa()) {
    m_redeRelogio.stop();
    return;
  }
  norvald::RedeTentativa::Observacao obs;
  if (m_svc.network != nullptr) {
    const auto& st = m_svc.network->state();
    obs.conectadoAoAlvo = st.connected && st.ssid == m_rede.tentativa.ssid();
    obs.ativando = st.resolving;
  }
  const auto fim = m_rede.tentativa.observar(obs, std::chrono::steady_clock::now());
  if (fim != norvald::RedeTentativa::Fim::Andamento) {
    redeConcluir(fim);
  }
}

void NorvaldCentralPanel::redeConcluir(norvald::RedeTentativa::Fim fim) {
  m_redeRelogio.stop();
  const std::string ssid = m_rede.tentativa.ssid();
  const std::string motivo = m_rede.tentativa.motivo();
  const bool oculta = !m_rede.perfilOculto.empty();
  if (fim == norvald::RedeTentativa::Fim::Sucesso) {
    if (oculta) {
      m_redeOculta.salvarNoDisco(m_rede.perfilOculto);
    }
    m_rede.fechar();
    m_rede.aviso.clear();
  } else if (fim == norvald::RedeTentativa::Fim::Falha) {
    if (oculta) {
      m_redeOculta.descartar(m_rede.perfilOculto);
      m_rede.perfilOculto.clear();
    }
    if (m_rede.modo() == RedeModo::Senha || m_rede.modo() == RedeModo::Oculta) {
      m_rede.erro = motivo;
      m_rede.focar = true;
    } else {
      m_rede.aviso = motivo + " Se a senha mudou, esqueça a rede e conecte de novo.";
    }
  }
  m_rede.tentativa.encerrar();
  m_paginaSuja = true;
  PanelManager::instance().refreshPanel("central");
}

void NorvaldCentralPanel::redeEnviar() {
  using norvald::redeSenhaProblema;
  if (m_rede.ocupado()) {
    return;
  }
  auto refazer = [this] {
    m_paginaSuja = true;
    PanelManager::instance().refreshPanel("central");
  };
  const auto agora = std::chrono::steady_clock::now();
  const auto vigiar = [this] {
    m_redeRelogio.startRepeating(std::chrono::seconds(1), [this] { redeConferirTentativa(); });
  };
  m_rede.erro.clear();

  if (m_rede.modo() == RedeModo::Sistema) {
    if (m_svc.networkSecrets != nullptr) {
      if (m_rede.pedido.isVpn()) {
        std::map<std::string, std::string> valores;
        for (const auto& campo : m_rede.pedido.fields) {
          valores.emplace(campo.key, campo.value);
        }
        m_svc.networkSecrets->submitSecrets(valores);
      } else {
        if (m_rede.senha.empty()) {
          m_rede.erro = "Digite a senha da rede.";
          return refazer();
        }
        m_svc.networkSecrets->submitSecret(m_rede.senha);
      }
    }
    m_rede.fechar();
    return refazer();
  }

  if (m_svc.network == nullptr) {
    return;
  }
  if (m_rede.modo() == RedeModo::Senha) {
    if (const auto p = redeSenhaProblema(m_rede.ap.keyManagement, m_rede.senha); !p.empty()) {
      m_rede.erro = p;
      return refazer();
    }
    if (!m_svc.network->activateAccessPoint(m_rede.ap, m_rede.senha)) {
      m_rede.erro = "Não deu para iniciar a conexão com esta rede.";
      return refazer();
    }
    m_rede.tentativa.iniciar(m_rede.ap.ssid, true, agora);
    vigiar();
    return refazer();
  }
  if (m_rede.modo() == RedeModo::Oculta) {
    const std::string& nome = m_rede.nomeOculto;
    if (nome.empty() || nome.size() > 32) {
      m_rede.erro = nome.empty() ? "Digite o nome da rede." : "O nome da rede passa de 32 caracteres.";
      return refazer();
    }
    if (m_rede.pedeSenha()) {
      if (const auto p = redeSenhaProblema(m_rede.tipoDeSenha(), m_rede.senha); !p.empty()) {
        m_rede.erro = p;
        return refazer();
      }
    }
    const auto r = m_redeOculta.conectar(nome, m_rede.segurancaOculta, m_rede.senha);
    if (!r.ok) {
      m_rede.erro = r.erro;
      return refazer();
    }
    m_rede.perfilOculto = r.perfil;
    m_rede.tentativa.iniciar(nome, m_rede.pedeSenha(), agora);
    vigiar();
    return refazer();
  }
}

// ── desenho ────────────────────────────────────────────────────────────────

std::unique_ptr<Flex> NorvaldCentralPanel::redeCartaoFormulario(float s) {
  auto k = cartao();
  const bool ocupado = m_rede.ocupado();
  const auto modo = m_rede.modo();
  std::string titulo;
  std::string sub;
  if (modo == RedeModo::Senha) {
    titulo = "Conectar a " + m_rede.ap.ssid;
    sub = ocupado ? "Conectando…" : "Rede protegida. Digite a senha.";
  } else if (modo == RedeModo::Oculta) {
    titulo = "Conectar a uma rede oculta";
    sub = ocupado ? "Conectando…" : "Digite o nome exato da rede e o tipo de proteção.";
  } else {
    titulo = m_rede.pedido.isVpn() ? "VPN " + m_rede.alvo() : "O sistema pediu a senha de " + m_rede.alvo();
    sub = m_rede.pedido.message.empty() ? "Digite para continuar." : m_rede.pedido.message;
  }
  juntar(*k, linha(titulo, sub));

  if (modo == RedeModo::Oculta) {
    Input* nome = nullptr;
    auto linhaNome = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = e::rGrupo * s, .paddingH = 0.0F},
                             ui::input({.out = &nome, .value = m_rede.nomeOculto, .placeholder = "Nome da rede",
                                        .fontSize = e::tCorpo * s, .controlHeight = 32 * s, .flexGrow = 1.0F,
                                        .onChange = [this](const std::string& t) { m_rede.nomeOculto = t; },
                                        .onSubmit = [this](const std::string&) { redeEnviar(); }}));
    k->addChild(std::move(linhaNome));
    if (m_rede.focar && nome != nullptr) {
      m_rede.focar = false;
      DeferredCall::callLater([a = nome->inputArea()] { PanelManager::instance().focusArea(a); });
    }
    auto seg = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = e::rGrupo * s, .paddingH = 0.0F});
    const std::pair<SegurancaOculta, const char*> opcoes[] = {{SegurancaOculta::Aberta, "Sem senha"},
                                                              {SegurancaOculta::Wpa2, "WPA / WPA2"},
                                                              {SegurancaOculta::Wpa3, "WPA3"}};
    for (const auto& [valor, texto] : opcoes) {
      seg->addChild(botao(texto, m_rede.segurancaOculta == valor, s, [this, valor] {
        m_rede.segurancaOculta = valor;
        m_rede.erro.clear();
        m_paginaSuja = true;
        PanelManager::instance().refreshPanel("central");
      }, !ocupado));
    }
    k->addChild(std::move(seg));
  }

  if (modo == RedeModo::Sistema && m_rede.pedido.isVpn()) {
    for (std::size_t i = 0; i < m_rede.pedido.fields.size(); ++i) {
      const auto& campo = m_rede.pedido.fields[i];
      k->addChild(ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = e::rGrupo * s, .paddingH = 0.0F},
                          ui::input({.value = campo.value, .placeholder = campo.label, .fontSize = e::tCorpo * s,
                                     .controlHeight = 32 * s, .passwordMode = campo.secret && !campo.echo,
                                     .flexGrow = 1.0F,
                                     .onChange = [this, i](const std::string& t) {
                                       if (i < m_rede.pedido.fields.size()) {
                                         m_rede.pedido.fields[i].value = t;
                                       }
                                     }})));
    }
  } else if (m_rede.pedeSenha()) {
    Input* campo = nullptr;
    k->addChild(campoSenha(
        s, m_rede.senha, m_rede.mostrarSenha, !m_rede.erro.empty(),
        [this](const std::string& t) { m_rede.senha = t; }, [this] { redeEnviar(); },
        [this](bool mostrar) { m_rede.mostrarSenha = mostrar; }, &campo));
    if (m_rede.focar && campo != nullptr && modo != RedeModo::Oculta) {
      m_rede.focar = false;
      DeferredCall::callLater([a = campo->inputArea()] { PanelManager::instance().focusArea(a); });
    }
  }
  if (!m_rede.erro.empty()) {
    k->addChild(textoErro(m_rede.erro, s));
  }

  auto acoes = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = e::rBloco * s, .paddingH = 0.0F},
                       ui::column({.flexGrow = 1.0F}));
  acoes->addChild(botao("Cancelar", false, s, [this] {
    if (m_rede.modo() == RedeModo::Sistema && m_svc.networkSecrets != nullptr) {
      m_svc.networkSecrets->cancelSecret();
    }
    if (!m_rede.perfilOculto.empty()) {
      m_redeOculta.descartar(m_rede.perfilOculto);
    }
    m_rede.tentativa.encerrar();
    m_redeRelogio.stop();
    m_rede.fechar();
    m_paginaSuja = true;
    PanelManager::instance().refreshPanel("central");
  }));
  acoes->addChild(botao(ocupado ? "Conectando…" : "Conectar", true, s, [this] { redeEnviar(); }, !ocupado));
  k->addChild(std::move(acoes));
  return k;
}

void NorvaldCentralPanel::redeLinhaDaRede(Flex& redes, const AccessPointInfo& ap, float s) {
  INetworkService& net = *m_svc.network;
  const bool salva = net.hasSavedConnection(ap.ssid);
  const bool tentando = m_rede.tentativa.ativa() && m_rede.tentativa.ssid() == ap.ssid;
  const bool empresarial = ap.isEnterprise() && !salva;
  const bool precisaSenha = !ap.active && !salva && ap.requiresCredentials();
  // 22/12/2026: o sinal sai do texto e vira medidor pequeno ao lado (padroes.h)
  std::string sub = ap.secured ? "Protegida" : "Aberta";
  if (tentando) {
    sub = "Conectando · " + sub;
  } else if (ap.active) {
    sub = "Conectada · " + sub;
  } else if (salva) {
    sub += " · salva";
  } else if (empresarial) {
    sub += " · corporativa (use o NetworkManager)";
  }
  auto lr = linha(ap.ssid, sub);
  // em meia tela os botões e o medidor passavam por cima do nome: o medidor cede o lugar
  if (!paginaEstreita(m_larguraPagina)) {
    const float fr = static_cast<float>(ap.strength) / 100.0F;
    lr->addChild(norvald::padroes::medidor(fr, 60 * s, s, norvald::padroes::tomDaFracao(fr)));
  }
  lr->addChild(ui::glyph({.glyph = ap.secured ? "lock" : "wifi", .glyphSize = e::iTexto * s, .color = norvald::central::terciario()}));
  const auto agendar = [this] { redeAtualizarDepois(1500); };

  if (ap.active) {
    lr->addChild(botao("Desconectar", false, s, [this, agendar] {
      m_svc.network->disconnect();
      agendar();
    }));
  } else if (!empresarial) {
    lr->addChild(botao("Conectar", true, s, [this, ap, precisaSenha, agendar] {
      if (precisaSenha) {
        m_rede.abrirSenha(ap);
        m_paginaSuja = true;
        PanelManager::instance().refreshPanel("central");
        return;
      }
      m_rede.aviso.clear();
      if (m_svc.network->activateAccessPoint(ap)) {
        m_rede.tentativa.iniciar(ap.ssid, false, std::chrono::steady_clock::now());
        m_redeRelogio.startRepeating(std::chrono::seconds(1), [this] { redeConferirTentativa(); });
      }
      agendar();
    }, !tentando && !m_rede.ocupado()));
  }
  if (salva) {
    const bool confirmando = m_rede.esquecerPendente == ap.ssid;
    lr->addChild(botao(confirmando ? "Esquecer mesmo?" : "Esquecer", false, s, [this, ap, confirmando, agendar] {
      if (!confirmando) {
        m_rede.esquecerPendente = ap.ssid;
        m_paginaSuja = true;
        PanelManager::instance().refreshPanel("central");
        return;
      }
      m_rede.esquecerPendente.clear();
      m_svc.network->forgetSsid(ap.ssid);
      agendar();
    }));
  }
  juntar(redes, std::move(lr));
}

void NorvaldCentralPanel::paginaRede(Flex& c) {
  const float s = contentScale();
  INetworkService* net = m_svc.network;
  std::string desc = "Sem rede";
  bool wifi = false;
  if (net != nullptr) {
    const auto& rede = net->state();
    wifi = rede.wirelessEnabled;
    if (m_rede.tentativa.ativa()) {
      desc = "Conectando a " + m_rede.tentativa.ssid() + "…";
    } else if (rede.connected && !rede.ssid.empty()) {
      desc = "Conectado a " + rede.ssid;
    } else if (rede.connected) {
      desc = "Conectado por cabo";
    } else if (wifi) {
      desc = "Wi-Fi ligado, sem conexão";
    }
  }
  c.addChild(titulo("Rede", desc));

  std::vector<AccessPointInfo> lista;
  if (net != nullptr && wifi) {
    lista = norvald::redeListaCompleta(net->accessPoints(),
                                       [net](const std::string& ssid) { return net->hasSavedConnection(ssid); });
  }
  // "Senha…" do painel rápido: abre o campo da rede certa
  if (const auto alvo = norvald::RedeFormulario::consumirAlvo(); alvo && m_rede.modo() == RedeModo::Nenhum) {
    for (const auto& ap : lista) {
      if (ap.ssid == *alvo && !ap.active && !ap.isEnterprise()) {
        m_rede.abrirSenha(ap);
        break;
      }
    }
  }

  const auto agendar = [this] { redeAtualizarDepois(1500); };

  // 22/12/2026: a rede conectada vira ficha no topo, com os dados técnicos em pares (só o que o serviço informa)
  if (net != nullptr && wifi && net->state().connected && !net->state().ssid.empty()) {
    const auto& st = net->state();
    const char* banda = network_display::wifiFrequencyBandLabel(st.frequencyMhz);
    std::vector<std::pair<std::string, std::string>> pares;
    if (st.signalStrength > 0) pares.emplace_back("Sinal", std::to_string(static_cast<int>(st.signalStrength)) + "%");
    if (banda != nullptr) pares.emplace_back("Banda", banda);
    if (!st.ipv4.empty()) pares.emplace_back("IP", st.ipv4);
    for (const auto& ap : lista) {
      if (ap.active) {
        pares.emplace_back("Segurança", ap.secured ? "Protegida" : "Aberta");
        break;
      }
    }
    c.addChild(norvald::padroes::ficha("wifi", st.ssid, banda != nullptr ? std::string("Conectada · ") + banda : "Conectada", s));
    if (!pares.empty()) c.addChild(norvald::padroes::chaveValor(pares, s));
  }

  auto k = cartao();
  auto l = linha("Wi-Fi", wifi ? "Ligado" : "Desligado");
  l->addChild(chave(wifi, [this, agendar](bool on) {
    if (m_svc.network != nullptr) {
      m_svc.network->setWirelessEnabled(on);
    }
    agendar();
  }));
  juntar(*k, std::move(l));
  if (net != nullptr && net->state().connected && net->state().ssid.empty() && !net->state().interfaceName.empty()) {
    juntar(*k, linha("Cabo", "Conectado em " + net->state().interfaceName +
                                 (net->state().ipv4.empty() ? "" : " · " + net->state().ipv4)));
  }
  c.addChild(std::move(k));

  if (!m_rede.aviso.empty()) {
    auto a = cartao();
    auto la = textoErro(m_rede.aviso, s);
    la->addChild(botao("Entendi", false, s, [this] {
      m_rede.aviso.clear();
      m_paginaSuja = true;
      PanelManager::instance().refreshPanel("central");
    }));
    juntar(*a, std::move(la));
    c.addChild(std::move(a));
  }

  if (m_rede.modo() != RedeModo::Nenhum) {
    c.addChild(redeCartaoFormulario(s));
  }

  if (net != nullptr && wifi) {
    auto redes = cartao();
    if (lista.empty()) {
      juntar(*redes, linha("Nenhuma rede por perto", net->state().scanning ? "Procurando…" : "Toque em Procurar"));
    }
    const std::size_t mostrar = m_rede.mostrarTodas ? lista.size() : std::min(lista.size(), kLinhasIniciais);
    for (std::size_t i = 0; i < mostrar; ++i) {
      redeLinhaDaRede(*redes, lista[i], s);
    }
    if (lista.size() > mostrar) {
      auto mais = linha("Mais " + std::to_string(lista.size() - mostrar) + " redes por perto", "");
      mais->addChild(botao("Mostrar", false, s, [this] {
        m_rede.mostrarTodas = true;
        m_paginaSuja = true;
        PanelManager::instance().refreshPanel("central");
      }));
      juntar(*redes, std::move(mais));
    }
    auto oculta = linha("Rede oculta", "Para redes que não aparecem na lista");
    oculta->addChild(botao("Outra rede…", false, s, [this] {
      m_rede.abrirOculta();
      m_paginaSuja = true;
      PanelManager::instance().refreshPanel("central");
    }, m_rede.modo() != RedeModo::Oculta));
    juntar(*redes, std::move(oculta));
    auto procurar = linha("Procurar redes", net->state().scanning ? "Procurando…" : "Atualiza a lista acima");
    procurar->addChild(botao("Procurar", false, s, [this, agendar] {
      if (m_svc.network != nullptr) {
        m_svc.network->requestScan();
      }
      agendar();
    }));
    juntar(*redes, std::move(procurar));
    c.addChild(std::move(redes));
  }

  if (net != nullptr && !net->vpnConnections().empty()) {
    auto vpns = cartao();
    for (const auto& vpn : net->vpnConnections()) {
      auto lv = linha("VPN · " + vpn.name, vpn.active ? "Conectada" : "Desconectada");
      lv->addChild(chave(vpn.active, [this, vpn, agendar](bool on) {
        if (m_svc.network != nullptr) {
          (void)(on ? m_svc.network->activateVpnConnection(vpn) : m_svc.network->deactivateVpnConnection(vpn));
        }
        agendar();
      }));
      juntar(*vpns, std::move(lv));
    }
    c.addChild(std::move(vpns));
  }
}
