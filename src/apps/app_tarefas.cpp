#include "apps/app_tarefas.h"

#include "apps/nucleo_app.h"
#include "apps/tela_app.h"
#include "shell/norvald/porta_casca.h"

namespace norvald::apps {

  namespace {
    // a lista na memória serve a uma conversa; depois disso, pergunta de novo ao Google (o celular também mexe nela)
    constexpr auto kLeituraVale = std::chrono::seconds(60);
  } // namespace

  AppTarefas::AppTarefas(NucleoApp& nucleo, const FichaApp& ficha)
      : m_nucleo(nucleo), m_acesso(nucleo.barramento), m_tarefas(nucleo.http, m_acesso, pastaDoApp(ficha)) {
    m_tarefas.setAoMudar([this] {
      m_janela.servicoMudou();
      m_espera.soltar();
    });
  }

  void AppTarefas::ligarTela(TelaApp& tela) {
    m_janela.initialize(tela.wayland, &tela.render, &m_nucleo.config, &m_tarefas);
  }

  void AppTarefas::abrir(const std::string& /*pedido*/) {
    m_pediuLeitura = std::chrono::steady_clock::now();
    m_janela.abrir(); // já pede a leitura
  }

  void AppTarefas::porta(const std::string& pedido, Responder responder) {
    const auto agora = std::chrono::steady_clock::now();
    const bool velha = m_pediuLeitura == std::chrono::steady_clock::time_point{} || agora - m_pediuLeitura > kLeituraVale;
    if (!velha && m_espera.vazia()) {
      responder(atender(pedido));
      return;
    }
    m_espera.juntar([this, pedido, responder = std::move(responder)] { responder(atender(pedido)); });
    if (velha) {
      m_pediuLeitura = agora;
      m_tarefas.atualizar();
    }
  }

  std::string AppTarefas::atender(const std::string& pedido) {
    porta::FonteDeTarefas t;
    t.pronta = m_tarefas.lido();
    t.falha = m_tarefas.falhaDeEscrita();
    t.tarefas = m_tarefas.tarefas();
    t.listas = m_tarefas.listas();
    t.criar = [this](const std::string& lista, const std::string& titulo, const std::string& notas,
                     const std::string& vence) { m_tarefas.criar(lista, titulo, notas, vence); };
    t.concluir = [this](const std::string& lista, const std::string& id, bool feita) {
      m_tarefas.concluir(lista, id, feita);
    };
    t.editar = [this](const std::string& lista, const std::string& id, const tarefas::api::Edicao& e) {
      m_tarefas.editar(lista, id, e);
    };
    const auto agora = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
    return porta::atender(pedido, nullptr, t, agenda::paraLocal(agenda::fusoLocal(), agora).dia);
  }

} // namespace norvald::apps
