#pragma once

// Norvald OS (21/12/2026): Cofre e chaves › Senhas guardadas, no lugar do seahorse. Mostrar e copiar pedem a senha
// do usuário (PAM, a mesma da tela de bloqueio), que vale 2 minutos.

#include "core/timer_manager.h"
#include "shell/norvald/cofre_dados.h"
#include "shell/norvald/cofre_prazo.h"
#include "shell/norvald/cofre_segredo.h"
#include "shell/norvald/cofre_servico.h"

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class Flex;
class Input;

namespace norvald {

  struct CofrePaginaGanchos {
    // reconstrói a página depois do evento (papelDepois), só se a seção ainda for o Cofre
    std::function<void()> refazer;
    // copia marcando como senha, para o histórico da casca não guardar; sem ele não há botão Copiar
    std::function<bool(std::string)> copiar;
    std::function<std::optional<std::string>()> textoCopiado;
    std::function<void()> limparCopia;
  };

  class CofrePagina {
  public:
    CofrePagina() = default;
    ~CofrePagina();
    CofrePagina(const CofrePagina&) = delete;
    CofrePagina& operator=(const CofrePagina&) = delete;

    void ligar(CofrePaginaGanchos ganchos) { m_ganchos = std::move(ganchos); }
    // acrescenta a parte das senhas a `pagina`
    void preencher(Flex& pagina, float escala);
    // ao sair da seção ou fechar: esconde o segredo e esquece a confirmação (a limpeza da cópia continua)
    void fechar();

  private:
    enum class Acao { Mostrar, Copiar, Apagar };
    struct Pedido {
      Acao acao;
      std::string item;
      std::string nome;
    };

    void preencherLista(Flex& lista);
    void preencherJanela(Flex& pagina);
    void recarregar();
    void pedirSegredo(Acao acao, const CofreItem& item);
    void confirmarSenha();
    void buscarSegredo(Acao acao, const std::string& item);
    void trancarOuAbrir(const std::string& colecao, bool abrir);
    void apagarConfirmado();
    void ocultar();
    void conferirCopia();
    void cancelarPedido();
    void refazer();

    CofrePaginaGanchos m_ganchos;
    CofreServico m_servico;
    std::vector<CofreColecao> m_colecoes;
    CofreFalha m_falha = CofreFalha::Nenhuma;
    bool m_lido = false;
    bool m_lendo = false;
    bool m_relerDepois = false;
    bool m_conferindo = false;
    bool m_aguardaJanela = false;
    std::string m_busca;
    std::string m_aviso;
    std::string m_erroSenha;
    std::optional<Pedido> m_pedido;
    CofrePrazo m_autorizado;
    std::string m_mostrando;
    CofreSegredo m_segredo;
    Timer m_someSegredo;
    Timer m_limpaCopia;
    std::array<unsigned char, 32> m_resumoCopia{};
    std::uint64_t m_geracao = 0;
    float m_escala = 1.0F;
    Flex* m_lista = nullptr;
    Input* m_campoSenha = nullptr;
    // respostas de threads não podem tocar na página depois que ela morre
    std::shared_ptr<bool> m_vivo = std::make_shared<bool>(true);
  };

} // namespace norvald
