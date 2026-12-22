#pragma once

// Norvald OS (20/12/2026): acompanha uma tentativa de conexão Wi-Fi até dar certo ou errado. O serviço de rede só avisa
// falha por notificação do sistema (notifyConnectFailed), sem callback; a Central precisa mostrar "senha errada" no
// próprio formulário. Então conferimos o estado a cada segundo: conectou na rede alvo = sucesso; ativou e parou sem
// conectar (duas conferências seguidas, porque o estado "conectado" atrasa um refresh) = falha.
// Quando o NetworkManager pede a senha de novo para a rede que acabamos de tentar, é a resposta mais certa de
// "senha incorreta": senhaRecusada() fecha a tentativa na hora.

#include <chrono>
#include <string>

namespace norvald {

  class RedeTentativa {
  public:
    using Instante = std::chrono::steady_clock::time_point;

    struct Observacao {
      bool conectadoAoAlvo = false; // state().connected e state().ssid == alvo
      bool ativando = false;        // state().resolving
    };

    enum class Fim { Andamento, Sucesso, Falha };

    // senhaNossa: a senha veio do formulário (se falhar, a causa provável é ela); falso = perfil salvo ou rede aberta
    void iniciar(const std::string& ssid, bool senhaNossa, Instante agora);
    Fim observar(const Observacao& obs, Instante agora);
    // o NetworkManager pediu a senha de novo; vale como falha só se a senha era nossa
    bool senhaRecusada();
    void encerrar() { m_ativa = false; }

    bool ativa() const noexcept { return m_ativa; }
    bool senhaNossa() const noexcept { return m_senhaNossa; }
    const std::string& ssid() const noexcept { return m_ssid; }
    // texto da última falha (pt-BR)
    const std::string& motivo() const noexcept { return m_motivo; }

  private:
    Fim falhar(std::string motivo);

    bool m_ativa = false;
    bool m_senhaNossa = false;
    bool m_visto = false; // o estado já mostrou "ativando" alguma vez
    int m_paradas = 0;    // conferências seguidas sem ativar e sem conectar
    std::string m_ssid;
    std::string m_motivo;
    Instante m_inicio{};
  };

} // namespace norvald
