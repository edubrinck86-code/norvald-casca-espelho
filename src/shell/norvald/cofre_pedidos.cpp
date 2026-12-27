#include "shell/norvald/cofre_pedidos.h"

#include "notification/notification_manager.h"
#include "shell/norvald/chaves_logica.h"
#include "shell/norvald/cofre_sessao.h"
#include "shell/norvald/cofre_tarefa.h"

#include <algorithm>
#include <chrono>
#include <set>
#include <utility>

namespace norvald {

  void CofrePedidos::esperar() {
    emSegundoPlano<CofreResposta>(
        m_vivo, [cliente = m_cliente, versao = m_versao] { return cliente.aguardar(versao); },
        [this](CofreResposta& r) {
          if (!r.ok()) {
            // serviço parado ou reiniciando: tenta de novo cada vez mais devagar
            m_versao = 0;
            m_semResposta = std::min(m_semResposta + 1, 6);
            m_denovo.start(std::chrono::seconds(5 << m_semResposta), [this] { esperar(); });
            return;
          }
          m_semResposta = 0;
          m_versao = r.versao;
          chegou(r);
          esperar();
        }
    );
  }

  void CofrePedidos::chegou(const CofreResposta& r) {
    std::set<std::string> ficam;
    for (const auto& p : r.pedidos) {
      const std::string par = p.app + "|" + p.chave; // dez chamadas iguais, um aviso só
      if (ficam.insert(par).second && !m_abertos.contains(par)) {
        mostrar(p, par);
      }
    }
    for (auto i = m_abertos.begin(); i != m_abertos.end();) {
      if (ficam.contains(i->first)) {
        ++i;
      } else {
        m_avisos.fechar(i->second);
        i = m_abertos.erase(i);
      }
    }
    if (r.batidas && m_avisoFechado == 0) {
      NotificationRequest n;
      n.appName = "Cofre";
      n.summary = "Um app precisa do Cofre";
      n.body = "Ele ainda não foi aberto desde que o computador ligou.";
      n.icon = "noctalia-glyph:key";
      n.timeout = 0;
      n.origin = NotificationOrigin::Internal;
      n.actions = {"abrir", "Abrir o Cofre"};
      n.actionHandler = [this, vivo = std::weak_ptr<bool>(m_vivo)](const std::string&, const std::string&) {
        if (!vivo.expired()) {
          m_abrirCofre();
        }
      };
      m_avisoFechado = m_avisos.mostrar(std::move(n));
    } else if (!r.batidas && m_avisoFechado != 0) {
      m_avisos.fechar(std::exchange(m_avisoFechado, 0));
    }
  }

  void CofrePedidos::mostrar(const CofrePedido& p, const std::string& par) {
    NotificationRequest n;
    n.appName = "Cofre";
    n.summary = p.appNome + " pede uma chave"; // o nome da chave vai embaixo: no título ele era cortado
    n.body = ChavesLogica::textoDoPedido(p);
    n.icon = "noctalia-glyph:key";
    n.timeout = 0; // some quando for decidido, ou quando o serviço desistir de esperar
    n.origin = NotificationOrigin::Internal;
    n.actions = {"uma_vez", "Permitir uma vez", "sempre", "Sempre", "negar", "Negar"};
    n.actionHandler = [this, p, vivo = std::weak_ptr<bool>(m_vivo)](const std::string& acao, const std::string&) {
      if (!vivo.expired()) {
        decidir(p, acao);
      }
    };
    m_abertos[par] = m_avisos.mostrar(std::move(n));
  }

  void CofrePedidos::avisar(const std::string& titulo, const std::string& texto) {
    NotificationRequest n;
    n.appName = "Cofre";
    n.summary = titulo;
    n.body = texto;
    n.icon = "noctalia-glyph:key";
    n.origin = NotificationOrigin::Internal;
    m_avisos.mostrar(std::move(n));
  }

  void CofrePedidos::decidir(const CofrePedido& p, const std::string& decisao) {
    // o aviso se fecha ao clicar; se ainda houver pedido igual, a próxima resposta abre outro
    m_abertos.erase(p.app + "|" + p.chave);
    auto& sessao = CofreSessao::unica();
    const auto pedirSenha = [this, p, decisao] {
      CofreSessao::unica().pendente =
          CofreDecisaoPendente{.pedido = p.id, .decisao = decisao, .frase = p.appNome + " usar " + p.chaveNome};
      m_abrirCofre();
    };
    if (decisao != "negar" && sessao.passe.empty()) {
      pedirSenha();
      return;
    }
    emSegundoPlano<CofreResposta>(
        m_vivo,
        [cliente = m_cliente, passe = sessao.passe, id = p.id, decisao] { return cliente.decidir(passe, id, decisao); },
        [this, pedirSenha](CofreResposta& r) {
          if (r.falha == "trancado") {
            zerarTexto(CofreSessao::unica().passe);
            pedirSenha();
          } else if (!r.ok()) {
            avisar("O pedido não vale mais", ChavesLogica::frase(r.falha == "nao_achei" ? "pedido_velho" : r.falha, 0));
          }
        }
    );
  }

} // namespace norvald
