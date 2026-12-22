#pragma once

// Norvald OS (20/12/2026): o estado do formulário de rede da Central (senha de rede protegida, rede oculta, pedido de
// senha vindo do NetworkManager). Fica fora do painel para ser testado sem tela. A página (central_pagina_rede.cpp)
// só desenha o que está aqui. A senha digitada é espelhada aqui a cada tecla porque a página é reconstruída quando o
// estado da rede muda, e isso apagaria o campo.

#include "dbus/network/network_secret_agent.h"
#include "dbus/network/network_types.h"
#include "shell/norvald/rede_oculta.h"
#include "shell/norvald/rede_tentativa.h"

#include <optional>
#include <string>
#include <vector>

namespace norvald {

  enum class RedeModo { Nenhum, Senha, Oculta, Sistema };

  class RedeFormulario {
  public:
    // "Senha…" do painel rápido: guarda a rede e a Central abre o campo dela ao montar a página
    static void pedirAlvo(const std::string& ssid);
    static std::optional<std::string> consumirAlvo();

    RedeModo modo() const noexcept { return m_modo; }
    void abrirSenha(const AccessPointInfo& ap);
    void abrirOculta();
    void abrirSistema(const NetworkSecretAgent::SecretRequest& pedido);
    // apaga a senha da memória e volta ao estado sem formulário
    void fechar();

    // true enquanto há tentativa em andamento (botões travados)
    bool ocupado() const noexcept { return tentativa.ativa(); }
    // nome da rede a que o formulário se refere
    std::string alvo() const;
    network_manager_security::KeyManagement tipoDeSenha() const;
    bool pedeSenha() const;

    AccessPointInfo ap;
    std::string senha;
    std::string nomeOculto;
    SegurancaOculta segurancaOculta = SegurancaOculta::Wpa2;
    std::string erro;  // dentro do formulário (senha curta, senha errada)
    std::string aviso; // fora dele (falhou uma rede salva)
    bool focar = false; // a página deve focar o campo ao montar
    bool mostrarSenha = false;
    bool mostrarTodas = false;
    std::string esquecerPendente; // rede esperando o segundo clique de "Esquecer"
    std::string perfilOculto;     // perfil criado no NM para a rede oculta em tentativa
    NetworkSecretAgent::SecretRequest pedido;
    RedeTentativa tentativa;

  private:
    RedeModo m_modo = RedeModo::Nenhum;
  };

} // namespace norvald
