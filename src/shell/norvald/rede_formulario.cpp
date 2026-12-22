#include "shell/norvald/rede_formulario.h"

namespace norvald {

  namespace {
    std::optional<std::string>& alvoPedido() {
      static std::optional<std::string> v;
      return v;
    }
  } // namespace

  void RedeFormulario::pedirAlvo(const std::string& ssid) { alvoPedido() = ssid; }

  std::optional<std::string> RedeFormulario::consumirAlvo() {
    auto v = std::move(alvoPedido());
    alvoPedido().reset();
    return v;
  }

  void RedeFormulario::abrirSenha(const AccessPointInfo& ponto) {
    fechar();
    m_modo = RedeModo::Senha;
    ap = ponto;
    focar = true;
  }

  void RedeFormulario::abrirOculta() {
    fechar();
    m_modo = RedeModo::Oculta;
    focar = true;
  }

  void RedeFormulario::abrirSistema(const NetworkSecretAgent::SecretRequest& p) {
    fechar();
    m_modo = RedeModo::Sistema;
    pedido = p;
    focar = true;
  }

  void RedeFormulario::fechar() {
    // a senha não fica na memória do painel depois de usada
    senha.assign(senha.size(), '\0');
    senha.clear();
    for (auto& campo : pedido.fields) {
      campo.value.assign(campo.value.size(), '\0');
      campo.value.clear();
    }
    pedido = {};
    m_modo = RedeModo::Nenhum;
    ap = {};
    nomeOculto.clear();
    segurancaOculta = SegurancaOculta::Wpa2;
    erro.clear();
    mostrarSenha = false;
    focar = false;
    perfilOculto.clear();
  }

  std::string RedeFormulario::alvo() const {
    switch (m_modo) {
    case RedeModo::Senha:
      return ap.ssid;
    case RedeModo::Oculta:
      return nomeOculto;
    case RedeModo::Sistema:
      return pedido.isVpn() ? pedido.connectionName : pedido.ssid;
    case RedeModo::Nenhum:
      break;
    }
    return {};
  }

  network_manager_security::KeyManagement RedeFormulario::tipoDeSenha() const {
    using network_manager_security::KeyManagement;
    if (m_modo == RedeModo::Senha) {
      return ap.keyManagement;
    }
    if (m_modo == RedeModo::Oculta) {
      return segurancaOculta == SegurancaOculta::Wpa3 ? KeyManagement::Sae
             : segurancaOculta == SegurancaOculta::Aberta ? KeyManagement::Owe
                                                          : KeyManagement::Psk;
    }
    // pedido do sistema: o NM já tem o perfil; só não vale a regra de tamanho do WPA
    return KeyManagement::Sae;
  }

  bool RedeFormulario::pedeSenha() const {
    return !(m_modo == RedeModo::Oculta && segurancaOculta == SegurancaOculta::Aberta);
  }

} // namespace norvald
