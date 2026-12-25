#include "shell/norvald/cofre_servico.h"

#include <future>
#include <map>
#include <memory>
#include <sdbus-c++/sdbus-c++.h>
#include <utility>

namespace norvald {
  namespace {

    const sdbus::ServiceName kNome{"org.freedesktop.secrets"};
    const sdbus::ObjectPath kRaiz{"/org/freedesktop/secrets"};
    constexpr const char* kServico = "org.freedesktop.Secret.Service";
    constexpr const char* kColecao = "org.freedesktop.Secret.Collection";
    constexpr const char* kItem = "org.freedesktop.Secret.Item";

    using Segredo = sdbus::Struct<sdbus::ObjectPath, std::vector<std::uint8_t>, std::vector<std::uint8_t>, std::string>;

    std::unique_ptr<sdbus::IProxy> objeto(sdbus::IConnection& con, const std::string& caminho) {
      return sdbus::createProxy(con, kNome, sdbus::ObjectPath{caminho});
    }

    // a mensagem do D-Bus é descartada de propósito: nada dela vai para tela ou log
    CofreFalha classificar(const sdbus::Error& e) {
      const std::string& n = e.getName();
      const bool ausente = n == "org.freedesktop.DBus.Error.ServiceUnknown"
          || n == "org.freedesktop.DBus.Error.NameHasNoOwner" || n.starts_with("org.freedesktop.DBus.Error.Spawn");
      return ausente ? CofreFalha::Ausente : CofreFalha::Erro;
    }

    template <typename F> CofreFalha tentar(F&& f) {
      try {
        auto con = sdbus::createSessionBusConnection();
        return f(*con);
      } catch (const sdbus::Error& e) {
        return classificar(e);
      } catch (const std::exception&) {
        return CofreFalha::Erro;
      }
    }

    // o serviço abre a própria janela de senha; aqui só se espera o sinal Completed
    CofreFalha cumprirPedido(sdbus::IConnection& con, const sdbus::ObjectPath& pedido, std::chrono::seconds espera) {
      if (pedido.empty() || pedido == "/") {
        return CofreFalha::Nenhuma;
      }
      auto feito = std::make_shared<std::promise<bool>>();
      auto resposta = feito->get_future();
      auto p = objeto(con, pedido);
      p->uponSignal("Completed")
          .onInterface("org.freedesktop.Secret.Prompt")
          .call([feito](bool dispensado, const sdbus::Variant&) {
            try {
              feito->set_value(dispensado);
            } catch (const std::future_error&) {
            }
          });
      con.enterEventLoopAsync();
      p->callMethod("Prompt").onInterface("org.freedesktop.Secret.Prompt").withArguments(std::string{});
      CofreFalha r = CofreFalha::Cancelado;
      if (resposta.wait_for(espera) == std::future_status::ready) {
        r = resposta.get() ? CofreFalha::Cancelado : CofreFalha::Nenhuma;
      } else {
        p->callMethod("Dismiss").onInterface("org.freedesktop.Secret.Prompt");
      }
      con.leaveEventLoop();
      return r;
    }

    CofreFalha trancaOuDestranca(const char* metodo, const std::string& colecao, std::chrono::seconds espera) {
      return tentar([&](sdbus::IConnection& con) {
        std::vector<sdbus::ObjectPath> prontos;
        sdbus::ObjectPath pedido;
        objeto(con, kRaiz)
            ->callMethod(metodo)
            .onInterface(kServico)
            .withArguments(std::vector<sdbus::ObjectPath>{sdbus::ObjectPath{colecao}})
            .storeResultsTo(prontos, pedido);
        return cumprirPedido(con, pedido, espera);
      });
    }

  } // namespace

  CofreFalha CofreServico::listar(std::vector<CofreColecao>& saida) const {
    saida.clear();
    return tentar([&](sdbus::IConnection& con) {
      auto raiz = objeto(con, kRaiz);
      const auto caminhos = raiz->getProperty("Collections").onInterface(kServico).get<std::vector<sdbus::ObjectPath>>();
      sdbus::ObjectPath padrao;
      raiz->callMethod("ReadAlias").onInterface(kServico).withArguments(std::string{"default"}).storeResultsTo(padrao);
      for (const auto& caminho : caminhos) {
        // um cofre ou item que some no meio da leitura não derruba a lista
        try {
          auto p = objeto(con, caminho);
          CofreColecao c;
          c.caminho = caminho;
          c.padrao = caminho == padrao;
          c.rotulo = p->getProperty("Label").onInterface(kColecao).get<std::string>();
          c.trancada = p->getProperty("Locked").onInterface(kColecao).get<bool>();
          if (!c.trancada) {
            for (const auto& item : p->getProperty("Items").onInterface(kColecao).get<std::vector<sdbus::ObjectPath>>()) {
              try {
                auto i = objeto(con, item);
                c.itens.push_back(
                    {.caminho = item,
                     .rotulo = i->getProperty("Label").onInterface(kItem).get<std::string>(),
                     .atributos =
                         i->getProperty("Attributes").onInterface(kItem).get<std::map<std::string, std::string>>()}
                );
              } catch (const sdbus::Error&) {
              }
            }
          }
          saida.push_back(std::move(c));
        } catch (const sdbus::Error&) {
        }
      }
      return CofreFalha::Nenhuma;
    });
  }

  CofreFalha CofreServico::destrancar(const std::string& colecao) const {
    return trancaOuDestranca("Unlock", colecao, m_espera);
  }

  CofreFalha CofreServico::trancar(const std::string& colecao) const {
    return trancaOuDestranca("Lock", colecao, m_espera);
  }

  CofreFalha CofreServico::ler(const std::string& item, CofreSegredo& saida) const {
    saida.limpar();
    return tentar([&](sdbus::IConnection& con) {
      auto raiz = objeto(con, kRaiz);
      sdbus::Variant ignorado;
      sdbus::ObjectPath sessao;
      raiz->callMethod("OpenSession")
          .onInterface(kServico)
          .withArguments(std::string{"plain"}, sdbus::Variant{std::string{}})
          .storeResultsTo(ignorado, sessao);
      Segredo segredo;
      objeto(con, item)->callMethod("GetSecret").onInterface(kItem).withArguments(sessao).storeResultsTo(segredo);
      saida.assumir(std::get<2>(segredo));
      try {
        objeto(con, sessao)->callMethod("Close").onInterface("org.freedesktop.Secret.Session");
      } catch (const sdbus::Error&) {
      }
      return CofreFalha::Nenhuma;
    });
  }

  CofreFalha CofreServico::apagar(const std::string& item) const {
    return tentar([&](sdbus::IConnection& con) {
      sdbus::ObjectPath pedido;
      objeto(con, item)->callMethod("Delete").onInterface(kItem).storeResultsTo(pedido);
      return cumprirPedido(con, pedido, m_espera);
    });
  }

} // namespace norvald
