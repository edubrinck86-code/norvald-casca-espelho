#include "shell/norvald/central_pagina_cofre.h"

#include "auth/pam_authenticator.h"
#include "core/deferred_call.h"
#include "shell/norvald/central_estilo.h"
#include "shell/norvald/cofre_logica.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/padroes.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"
#include "ui/controls/button.h"
#include "ui/controls/flex.h"
#include "ui/controls/input.h"
#include "ui/controls/label.h"

#include <ctime>
#include <sodium.h>
#include <thread>
#include <utility>

namespace e = norvald::estilo;

namespace norvald {
  namespace {

    constexpr auto kValeSenha = std::chrono::minutes(2);
    constexpr auto kSomeSegredo = std::chrono::seconds(30);

    // conta também o tempo suspenso: fechar a tampa não estende a autorização
    std::chrono::milliseconds agora() {
      timespec t{};
      ::clock_gettime(CLOCK_BOOTTIME, &t);
      return std::chrono::seconds(t.tv_sec) + std::chrono::milliseconds(t.tv_nsec / 1000000);
    }

    void zerar(std::string& s) {
      if (!s.empty()) {
        sodium_memzero(s.data(), s.size());
      }
      s.clear();
    }

    std::array<unsigned char, 32> resumo(std::string_view s) {
      std::array<unsigned char, 32> h{};
      crypto_generichash(h.data(), h.size(), reinterpret_cast<const unsigned char*>(s.data()), s.size(), nullptr, 0);
      return h;
    }

    // roda `trabalho` fora da linha principal e entrega o resultado nela, se a página ainda existir
    template <typename T>
    void emSegundoPlano(std::weak_ptr<bool> vivo, std::function<T()> trabalho, std::function<void(T&)> fim) {
      std::thread([vivo = std::move(vivo), trabalho = std::move(trabalho), fim = std::move(fim)] {
        auto r = std::make_shared<T>(trabalho());
        DeferredCall::callLater([vivo, fim, r] {
          if (!vivo.expired()) {
            fim(*r);
          }
        });
      }).detach();
    }

    const char* textoDaFalha(CofreFalha f) {
      switch (f) {
        case CofreFalha::Ausente: return "O serviço de senhas não está rodando.";
        case CofreFalha::Cancelado: return "A janela da senha do cofre foi fechada.";
        case CofreFalha::Erro: return "O cofre não respondeu como esperado. Tente Atualizar.";
        case CofreFalha::Nenhuma: break;
      }
      return "";
    }

    std::unique_ptr<Button> botao(const std::string& texto, bool principal, float s, std::function<void()> aoClicar) {
      return ui::button({.text = texto, .fontSize = e::tLegenda * s, .customPalette = central::botao(principal),
                         .paddingV = e::rGrupo * s, .paddingH = e::rGrupo * s, .radius = central::kRaioLinha * s,
                         .onClick = std::move(aoClicar)});
    }

    std::unique_ptr<Label> texto(const std::string& t, float s, ColorSpec cor) {
      return ui::label({.text = t, .fontSize = e::tCorpo * s, .color = std::move(cor), .maxWidth = 520 * s});
    }

  } // namespace

  CofrePagina::~CofrePagina() { *m_vivo = false; }

  void CofrePagina::refazer() {
    if (m_ganchos.refazer) {
      m_ganchos.refazer();
    }
  }

  void CofrePagina::fechar() {
    ++m_geracao;
    m_autorizado.encerrar();
    m_someSegredo.stop();
    m_segredo.limpar();
    m_mostrando.clear();
    m_pedido.reset();
    m_conferindo = false;
    m_erroSenha.clear();
    m_aviso.clear();
    m_busca.clear();
    m_lido = false;
    m_lista = nullptr;
    m_campoSenha = nullptr;
  }

  void CofrePagina::recarregar() {
    if (m_lendo) {
      m_relerDepois = true; // a leitura em curso pode ser de antes da mudança
      return;
    }
    m_lendo = true;
    using Leitura = std::pair<CofreFalha, std::vector<CofreColecao>>;
    emSegundoPlano<Leitura>(
        m_vivo,
        [servico = m_servico] {
          Leitura r;
          r.first = servico.listar(r.second);
          return r;
        },
        [this](Leitura& r) {
          m_lendo = false;
          m_lido = true;
          m_falha = r.first;
          m_colecoes = std::move(r.second);
          if (std::exchange(m_relerDepois, false)) {
            recarregar();
          }
          refazer();
        }
    );
  }

  void CofrePagina::preencher(Flex& pagina, float escala) {
    m_escala = escala;
    m_lista = nullptr;
    m_campoSenha = nullptr;
    const float s = escala;
    pagina.addChild(central::rotulo("Senhas guardadas", s));
    if (!m_lido) {
      recarregar();
      pagina.addChild(padroes::ficha("key", "Lendo os cofres…", "", s));
      return;
    }
    if (m_pedido) {
      preencherJanela(pagina);
      return;
    }
    if (m_falha == CofreFalha::Ausente) {
      pagina.addChild(padroes::ficha("key", "Serviço de senhas ausente",
                                     "Nenhum programa está guardando senhas nesta sessão.", s, padroes::Tom::Atencao));
    } else if (m_falha != CofreFalha::Nenhuma) {
      pagina.addChild(padroes::aviso(padroes::Tom::Erro, "Não deu para ler os cofres", textoDaFalha(m_falha), s));
    }
    if (!m_aviso.empty()) {
      pagina.addChild(padroes::aviso(padroes::Tom::Atencao, m_aviso, "", s));
    }

    auto topo = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s});
    topo->addChild(ui::row(
        {.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = e::rColado * s, .paddingH = e::rBloco * s,
         .fill = central::vela(0.06F), .radius = 999.0F, .border = central::linhaV4(), .borderWidth = 1.0F,
         .flexGrow = 1.0F},
        ui::glyph({.glyph = "search", .glyphSize = e::iTexto * s, .color = central::terciario()}),
        ui::input({.value = m_busca, .placeholder = "Buscar por nome, app ou site", .fontSize = e::tCorpo * s,
                   .controlHeight = 30 * s, .horizontalPadding = 0.0F, .clearButtonEnabled = false,
                   .frameVisible = false, .flexGrow = 1.0F, .onChange = [this](const std::string& t) {
                     m_busca = t;
                     if (m_lista != nullptr) {
                       m_lista->clearChildren();
                       preencherLista(*m_lista);
                       PanelManager::instance().refreshPanel("central");
                     }
                   }})));
    topo->addChild(botao("Atualizar", false, s, [this] {
      m_aviso.clear();
      recarregar();
    }));
    pagina.addChild(std::move(topo));

    auto lista = ui::column({.out = &m_lista, .align = FlexAlign::Stretch, .gap = e::rBloco * s});
    preencherLista(*lista);
    pagina.addChild(std::move(lista));
  }

  void CofrePagina::preencherLista(Flex& lista) {
    const float s = m_escala;
    const auto colecoes = CofreLogica::agrupar(m_colecoes, m_busca);
    if (colecoes.empty()) {
      if (m_falha == CofreFalha::Nenhuma) {
        lista.addChild(texto(m_busca.empty() ? "Nenhum cofre ainda. Um app cria o primeiro ao guardar uma senha."
                                             : "Nada encontrado nos cofres abertos.",
                             s, central::terciario()));
      }
      return;
    }
    for (const auto& col : colecoes) {
      auto k = central::cartao(s);
      auto cab = central::linha(CofreLogica::nomeColecao(col),
                                std::string(col.trancada ? "Trancado" : "Aberto") + (col.padrao ? " · cofre padrão" : ""),
                                s);
      cab->addChild(ui::glyph({.glyph = col.trancada ? "lock" : "lock-open", .glyphSize = e::iBotao * s,
                               .color = col.padrao ? central::cobreA() : central::terciario()}));
      // o cofre temporário não tranca
      if (!col.caminho.ends_with("/session")) {
        cab->addChild(botao(col.trancada ? "Abrir" : "Trancar", col.trancada, s,
                            [this, caminho = col.caminho, abrir = col.trancada] { trancarOuAbrir(caminho, abrir); }));
      }
      k->addChild(std::move(cab));

      const auto separar = [&k] {
        k->addChild(ui::separator({.color = central::linhaV4(), .thickness = 1.0F, .spacing = 0.0F}));
      };
      if (col.trancada || col.itens.empty()) {
        separar();
        k->addChild(central::linha(col.trancada ? "Abra o cofre para ver o que está guardado" : "Cofre vazio", "", s));
      }
      for (const auto& item : col.itens) {
        separar();
        auto nomes = ui::column({.align = FlexAlign::Start, .gap = 2 * s, .flexGrow = 1.0F});
        nomes->addChild(ui::label({.text = CofreLogica::nome(item), .fontSize = e::tCorpo * s, .color = e::tinta(),
                                   .maxWidth = 360 * s, .maxLines = 1}));
        if (const auto sub = CofreLogica::subtitulo(item); !sub.empty()) {
          nomes->addChild(ui::label({.text = sub, .fontSize = e::tLegenda * s, .color = central::terciario(),
                                     .maxWidth = 360 * s, .maxLines = 1}));
        }
        const bool aberto = m_mostrando == item.caminho && !m_segredo.vazio();
        if (aberto) {
          nomes->addChild(ui::label({.text = std::string(m_segredo.texto()), .fontSize = e::tCorpo * s,
                                     .color = central::cobreA(), .maxWidth = 360 * s, .maxLines = 6}));
        }
        auto linha = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = e::rGrupo * s,
                              .paddingH = 0.0F, .minHeight = e::alturaLinhaAjuste * s},
                             std::move(nomes));
        linha->addChild(botao(aberto ? "Ocultar" : "Mostrar", false, s, [this, aberto, item] {
          if (aberto) {
            ocultar();
          } else {
            pedirSegredo(Acao::Mostrar, item);
          }
        }));
        if (m_ganchos.copiar) {
          linha->addChild(botao("Copiar", false, s, [this, item] { pedirSegredo(Acao::Copiar, item); }));
        }
        linha->addChild(botao("Apagar", false, s, [this, item] {
          ocultar();
          m_pedido = Pedido{.acao = Acao::Apagar, .item = item.caminho, .nome = CofreLogica::nome(item)};
          refazer();
        }));
        k->addChild(std::move(linha));
      }
      lista.addChild(std::move(k));
    }
  }

  // a "janela" ocupa o lugar da lista: abrir outro painel fecharia as Configurações
  void CofrePagina::preencherJanela(Flex& pagina) {
    const float s = m_escala;
    const bool apagar = m_pedido->acao == Acao::Apagar;
    auto k = central::cartao(s);
    k->setGap(e::rBloco * s);
    k->setPadding(e::rCartao * s, e::rCartao * s);
    k->addChild(ui::label({.text = apagar ? "Apagar “" + m_pedido->nome + "”?" : std::string("Confirme que é você"),
                           .fontSize = e::tTitulo * s, .fontFamily = std::string(e::fonteSerifa), .color = e::tinta(),
                           .maxWidth = 520 * s, .maxLines = 2}));
    k->addChild(texto(apagar ? "Não tem volta. O app que usa essa senha vai pedir de novo."
                             : "Digite a sua senha de usuário para ver “" + m_pedido->nome + "”. Vale por 2 minutos.",
                      s, e::tinta2()));
    if (!apagar) {
      k->addChild(ui::input({.out = &m_campoSenha, .placeholder = "Sua senha", .fontSize = e::tCorpo * s,
                             .controlHeight = 32 * s, .passwordMode = true, .enabled = !m_conferindo,
                             .onSubmit = [this](const std::string&) { confirmarSenha(); }}));
      if (!m_erroSenha.empty()) {
        k->addChild(texto(m_erroSenha, s, e::erro()));
      }
    }
    auto botoes = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s});
    if (apagar) {
      // o destaque fica no Cancelar, como na janela de desligar
      botoes->addChild(botao("Cancelar", true, s, [this] { cancelarPedido(); }));
      botoes->addChild(botao("Apagar", false, s, [this] { apagarConfirmado(); }));
    } else {
      botoes->addChild(botao(m_conferindo ? "Conferindo…" : "Confirmar", true, s, [this] { confirmarSenha(); }));
      botoes->addChild(botao("Cancelar", false, s, [this] { cancelarPedido(); }));
    }
    k->addChild(std::move(botoes));
    pagina.addChild(std::move(k));
    if (m_campoSenha != nullptr && !m_conferindo) {
      DeferredCall::callLater([this, vivo = std::weak_ptr<bool>(m_vivo), geracao = m_geracao, campo = m_campoSenha,
                               area = m_campoSenha->inputArea()] {
        if (!vivo.expired() && geracao == m_geracao && campo == m_campoSenha) {
          PanelManager::instance().focusArea(area);
        }
      });
    }
  }

  void CofrePagina::cancelarPedido() {
    ++m_geracao;
    m_pedido.reset();
    m_conferindo = false;
    m_erroSenha.clear();
    refazer();
  }

  void CofrePagina::pedirSegredo(Acao acao, const CofreItem& item) {
    ocultar();
    m_aviso.clear();
    if (m_autorizado.vale(agora())) {
      buscarSegredo(acao, item.caminho);
      return;
    }
    m_pedido = Pedido{.acao = acao, .item = item.caminho, .nome = CofreLogica::nome(item)};
    m_erroSenha.clear();
    refazer();
  }

  void CofrePagina::confirmarSenha() {
    if (m_conferindo || !m_pedido || m_campoSenha == nullptr) {
      return;
    }
    auto senha = std::make_shared<std::string>(m_campoSenha->value());
    if (senha->empty()) {
      return;
    }
    // zera o texto dentro do campo antes de esvaziar
    auto& noCampo = const_cast<std::string&>(m_campoSenha->value());
    sodium_memzero(noCampo.data(), noCampo.size());
    m_campoSenha->setValue("");
    m_conferindo = true;
    m_erroSenha.clear();
    emSegundoPlano<PamAuthenticator::Result>(
        m_vivo,
        [senha] {
          const PamAuthenticator::Messages msgs{.startFailed = "Não deu para conferir a senha.",
                                                .userUnavailable = "Não deu para identificar o usuário.",
                                                .authenticationFailed = "Senha incorreta."};
          auto r = PamAuthenticator().authenticateCurrentUser(*senha, msgs);
          zerar(*senha);
          return r;
        },
        [this, geracao = m_geracao](PamAuthenticator::Result& r) {
          if (geracao != m_geracao || !m_pedido) {
            return;
          }
          m_conferindo = false;
          if (!r.success) {
            m_erroSenha = r.message.empty() ? "Senha incorreta." : r.message;
            refazer();
            return;
          }
          m_autorizado.iniciar(agora(), kValeSenha);
          const Pedido p = *m_pedido;
          m_pedido.reset();
          buscarSegredo(p.acao, p.item);
          refazer();
        }
    );
    refazer();
  }

  void CofrePagina::buscarSegredo(Acao acao, const std::string& item) {
    struct Leitura {
      CofreFalha falha;
      CofreSegredo segredo;
    };
    emSegundoPlano<Leitura>(
        m_vivo,
        [servico = m_servico, item] {
          Leitura r;
          r.falha = servico.ler(item, r.segredo);
          return r;
        },
        [this, acao, item, geracao = m_geracao](Leitura& r) {
          if (geracao != m_geracao) {
            return;
          }
          if (r.falha != CofreFalha::Nenhuma) {
            m_aviso = textoDaFalha(r.falha);
          } else if (r.segredo.vazio() || !CofreLogica::ehTexto(r.segredo.texto())) {
            m_aviso = "Este item não é um texto; não dá para mostrar nem copiar.";
          } else if (acao == Acao::Mostrar) {
            m_segredo = std::move(r.segredo);
            m_mostrando = item;
            m_someSegredo.start(kSomeSegredo, [this] { ocultar(); refazer(); });
          } else if (m_ganchos.copiar && m_ganchos.copiar(std::string(r.segredo.texto()))) {
            m_resumoCopia = resumo(r.segredo.texto());
            m_limpaCopia.start(kSomeSegredo, [this] { conferirCopia(); });
            m_aviso = "Copiado. Sai da área de transferência em 30 segundos.";
          } else {
            m_aviso = "Não deu para copiar.";
          }
          refazer();
        }
    );
  }

  void CofrePagina::ocultar() {
    m_someSegredo.stop();
    const bool havia = !m_segredo.vazio();
    m_segredo.limpar();
    m_mostrando.clear();
    if (havia) {
      refazer();
    }
  }

  // só limpa se o que está na área de transferência ainda é o que saiu daqui
  void CofrePagina::conferirCopia() {
    if (!m_ganchos.textoCopiado || !m_ganchos.limparCopia) {
      return;
    }
    auto atual = m_ganchos.textoCopiado();
    if (!atual) {
      return;
    }
    if (resumo(*atual) == m_resumoCopia) {
      m_ganchos.limparCopia();
    }
    zerar(*atual);
  }

  void CofrePagina::trancarOuAbrir(const std::string& colecao, bool abrir) {
    if (m_aguardaJanela) {
      return;
    }
    ocultar();
    if (!abrir) {
      m_autorizado.encerrar();
    }
    m_aguardaJanela = true;
    // a janela de senha do serviço pode nascer atrás das Configurações
    m_aviso = abrir ? "Aguardando a senha do cofre. Se a janela não aparecer, minimize as Configurações." : "";
    emSegundoPlano<CofreFalha>(
        m_vivo,
        [servico = m_servico, colecao, abrir] { return abrir ? servico.destrancar(colecao) : servico.trancar(colecao); },
        [this](CofreFalha& f) {
          m_aguardaJanela = false;
          m_aviso = textoDaFalha(f);
          recarregar();
        }
    );
    refazer();
  }

  void CofrePagina::apagarConfirmado() {
    if (!m_pedido || m_pedido->acao != Acao::Apagar) {
      return;
    }
    const std::string item = m_pedido->item;
    m_pedido.reset();
    emSegundoPlano<CofreFalha>(
        m_vivo, [servico = m_servico, item] { return servico.apagar(item); },
        [this](CofreFalha& f) {
          m_aviso = textoDaFalha(f);
          recarregar();
        }
    );
    refazer();
  }

} // namespace norvald
