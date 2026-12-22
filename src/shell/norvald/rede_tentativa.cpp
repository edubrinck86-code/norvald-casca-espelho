#include "shell/norvald/rede_tentativa.h"

namespace norvald {

  namespace {
    constexpr auto kLimiteAtivando = std::chrono::seconds(45);
    constexpr auto kLimiteSemComecar = std::chrono::seconds(10);
    constexpr int kParadasParaFalhar = 2;
  } // namespace

  void RedeTentativa::iniciar(const std::string& ssid, bool senhaNossa, Instante agora) {
    m_ativa = true;
    m_senhaNossa = senhaNossa;
    m_visto = false;
    m_paradas = 0;
    m_ssid = ssid;
    m_motivo.clear();
    m_inicio = agora;
  }

  RedeTentativa::Fim RedeTentativa::falhar(std::string motivo) {
    m_ativa = false;
    m_motivo = std::move(motivo);
    return Fim::Falha;
  }

  RedeTentativa::Fim RedeTentativa::observar(const Observacao& obs, Instante agora) {
    if (!m_ativa) {
      return Fim::Andamento;
    }
    if (obs.conectadoAoAlvo) {
      m_ativa = false;
      return Fim::Sucesso;
    }
    const auto decorrido = agora - m_inicio;
    if (obs.ativando) {
      m_visto = true;
      m_paradas = 0;
      if (decorrido > kLimiteAtivando) {
        return falhar("A rede não respondeu a tempo.");
      }
      return Fim::Andamento;
    }
    if (m_visto) {
      if (++m_paradas >= kParadasParaFalhar) {
        return falhar(m_senhaNossa ? "Não conectou. A senha pode estar errada." : "Não conectou à rede.");
      }
      return Fim::Andamento;
    }
    if (decorrido > kLimiteSemComecar) {
      return falhar("A conexão não chegou a começar.");
    }
    return Fim::Andamento;
  }

  bool RedeTentativa::senhaRecusada() {
    if (!m_ativa || !m_senhaNossa) {
      return false;
    }
    falhar("Senha incorreta.");
    return true;
  }

} // namespace norvald
