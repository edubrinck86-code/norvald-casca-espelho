#pragma once

// Norvald OS (22/12/2026): Cofre e chaves › Chaves de API, Senhas, Apps e Histórico, no nosso cofre (serviço norvald-cofre).
// A senha é a do computador. Os valores nunca vêm na lista: só um por vez, quando a pessoa pede.

#include "core/timer_manager.h"
#include "shell/norvald/cofre_cliente.h"
#include "shell/norvald/cofre_copia.h"
#include "shell/norvald/cofre_tela_ganchos.h"
#include "shell/norvald/cofre_sessao.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class Flex;
class Input;

namespace norvald {

  class ChavesPagina {
  public:
    ChavesPagina() = default;
    ~ChavesPagina();
    ChavesPagina(const ChavesPagina&) = delete;
    ChavesPagina& operator=(const ChavesPagina&) = delete;

    void ligar(CofreTelaGanchos tela, CofreCopiaGanchos copia) {
      m_tela = std::move(tela);
      m_copia.ligar(std::move(copia));
    }
    // estado do cofre e, se aberto, os itens do `tipo` ("chave", "senha", "app") ou o "historico"
    void preencher(Flex& pagina, const std::string& tipo, float escala);
    // ao trocar de aba: volta para a lista e some com o que estava à vista
    void recolher();
    // ao sair da seção ou fechar: idem, e relê na volta
    void fechar();

  private:
    // o que está sendo criado ou mudado; `item.id` vazio = novo
    struct Ficha {
      CofreEntrada item;
      std::string valor;
      std::string limite; // como foi digitado
      bool mudaValor = false;
      bool aVista = false;
    };

    void telaSenha(Flex& pagina);
    void telaLista(Flex& pagina);
    void telaItem(Flex& pagina, const CofreEntrada& item);
    void telaFicha(Flex& pagina);
    void telaHistorico(Flex& pagina);
    void quemPodeUsar(Flex& pagina, const CofreEntrada& chave);
    void oQueUsa(Flex& pagina, const CofreEntrada& app);
    void mudarRegra(const std::string& chave, const std::string& app, const std::string& regra);
    void cumprirPendente();
    void sugerirEndereco();
    void telaApagar(Flex& pagina, const CofreEntrada& item);
    void estadoAberto(Flex& pagina);

    // Tab e Enter andam pelos campos; Enter no último guarda
    void campo(Flex& linha, const std::string& rotulo, std::string& (*qual)(Ficha&), const std::string& exemplo);
    void andar(std::size_t de, int passo);
    [[nodiscard]] std::function<bool(std::uint32_t, std::uint32_t)> teclas(std::size_t n);
    void focar(Input* campo);
    void pedir(std::function<CofreResposta(const CofreCliente&)> trabalho, std::function<void(CofreResposta&)> fim);
    void aplicarEstado(const CofreResposta& r);
    void reler();
    void enviarSenha();
    void entrar(CofreResposta& r);
    void trancar();
    void revelar(const std::string& id, bool copiar);
    void guardar();
    void gerar();
    void guardarCopia();
    void ocultar();
    void esquecerFicha();
    void refazer();
    [[nodiscard]] const CofreEntrada* achar(const std::string& id) const;

    CofreCliente m_cliente;
    CofreCopia m_copia;
    CofreTelaGanchos m_tela;
    std::vector<CofreEntrada> m_itens;
    std::string& m_passe = CofreSessao::unica().passe;
    std::vector<CofreEvento> m_historico;
    bool m_historicoLido = false;
    std::string m_tipo;
    std::string m_falha;
    std::string m_aviso;
    std::string m_erro;
    std::string m_aberto; // id do item em detalhe
    std::string m_senhaNova; // a do computador, enquanto se pede a antiga do cofre
    std::optional<Ficha> m_ficha;
    CofreSegredo m_segredo;
    Timer m_someSegredo;
    Timer m_prazo;
    bool m_lido = false;
    bool m_existe = false;
    bool m_ocupado = false;
    bool m_apagando = false;
    bool m_pedeAntiga = false;
    std::uint64_t m_geracao = 0;
    float m_escala = 1.0F;
    Input* m_campoSenha = nullptr;
    std::vector<Input*> m_campos; // da ficha, na ordem da tela
    std::shared_ptr<bool> m_vivo = std::make_shared<bool>(true);
  };

} // namespace norvald
