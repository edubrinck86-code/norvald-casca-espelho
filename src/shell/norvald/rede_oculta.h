#pragma once

// Norvald OS (20/12/2026): conectar a uma rede Wi-Fi oculta (que não aparece na lista). O serviço de rede só sabe
// ativar um ponto de acesso que o NetworkManager já viu; rede oculta precisa de um perfil novo com hidden=true.
// A chamada é síncrona numa conexão própria do barramento do sistema (responde em milissegundos: o NM só devolve
// quando a ativação começa). O perfil nasce em memória e só vai para o disco se conectar; se falhar, é apagado.

#include <map>
#include <memory>
#include <sdbus-c++/sdbus-c++.h>
#include <string>

namespace norvald {

  enum class SegurancaOculta { Aberta, Wpa2, Wpa3 };

  struct ResultadoOculta {
    bool ok = false;
    std::string erro;   // pt-BR, quando !ok
    std::string perfil; // caminho do perfil criado no NM (para salvar ou apagar depois)
  };

  class RedeOculta {
  public:
    using Ajustes = std::map<std::string, std::map<std::string, sdbus::Variant>>;

    // o perfil que o NM recebe (testável sem barramento)
    static Ajustes montarAjustes(const std::string& ssid, SegurancaOculta seguranca, const std::string& senha);

    ResultadoOculta conectar(const std::string& ssid, SegurancaOculta seguranca, const std::string& senha);
    // conectou: grava o perfil no disco para a rede lembrar da senha
    void salvarNoDisco(const std::string& perfil);
    // falhou: tira o perfil em memória
    void descartar(const std::string& perfil);

  private:
    sdbus::IConnection& conexao();
    std::string dispositivoWifi();

    std::unique_ptr<sdbus::IConnection> m_conexao;
  };

} // namespace norvald
