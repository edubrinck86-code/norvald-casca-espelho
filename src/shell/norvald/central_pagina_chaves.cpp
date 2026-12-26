#include "shell/norvald/central_pagina_chaves.h"

#include "auth/pam_authenticator.h"
#include "shell/norvald/central_estilo.h"
#include "shell/norvald/chaves_logica.h"
#include "shell/norvald/cofre_logica.h"
#include "shell/norvald/cofre_tarefa.h"
#include "shell/norvald/padroes.h"
#include "shell/panel/panel_manager.h"
#include "ui/builders.h"
#include "ui/controls/button.h"
#include "ui/controls/flex.h"
#include "ui/controls/input.h"
#include "ui/controls/label.h"

#include <utility>
#include <xkbcommon/xkbcommon-keysyms.h>

namespace e = norvald::estilo;

namespace norvald {
  namespace {

    constexpr auto kSomeSegredo = std::chrono::seconds(30);
    constexpr int kTamanhoGerado = 24;

    std::unique_ptr<Button> botao(const std::string& texto, bool principal, float s, std::function<void()> aoClicar,
                                  bool ligado = true) {
      return ui::button({.text = texto, .fontSize = e::tLegenda * s, .enabled = ligado,
                         .customPalette = central::botao(principal), .paddingV = e::rGrupo * s,
                         .paddingH = e::rBloco * s, .radius = central::kRaioLinha * s, .onClick = std::move(aoClicar)});
    }

    std::unique_ptr<Label> texto(const std::string& t, float s, ColorSpec cor) {
      return ui::label({.text = t, .fontSize = e::tCorpo * s, .color = std::move(cor), .maxWidth = 520 * s});
    }

    std::unique_ptr<Flex> cartaoComTitulo(const std::string& titulo, const std::string& detalhe, float s) {
      auto k = central::cartao(s);
      k->setGap(e::rBloco * s);
      k->setPadding(e::rCartao * s, e::rCartao * s);
      k->addChild(ui::label({.text = titulo, .fontSize = e::tTitulo * s, .fontFamily = std::string(e::fonteSerifa),
                             .color = e::tinta(), .maxWidth = 520 * s, .maxLines = 2}));
      if (!detalhe.empty()) {
        k->addChild(texto(detalhe, s, e::tinta2()));
      }
      return k;
    }

    std::unique_ptr<Flex> fileira(float s) { return ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s}); }

    std::unique_ptr<Node> fio() {
      return ui::separator({.color = central::linhaV4(), .thickness = 1.0F, .spacing = 0.0F});
    }

  } // namespace

  ChavesPagina::~ChavesPagina() {
    *m_vivo = false;
    esquecerFicha();
    zerarTexto(m_senhaNova);
  }

  void ChavesPagina::refazer() {
    if (m_refazer) {
      m_refazer();
    }
  }

  void ChavesPagina::esquecerFicha() {
    if (m_ficha) {
      zerarTexto(m_ficha->valor);
      m_ficha.reset();
    }
  }

  void ChavesPagina::recolher() {
    m_historicoLido = false; // relido a cada visita
    ++m_geracao; // resposta de antes não mexe mais na tela
    if (std::exchange(m_ocupado, false)) {
      m_lido = false; // a resposta perdida pode ter mudado o cofre
    }
    m_apagando = false;
    m_pedeAntiga = false;
    m_someSegredo.stop();
    m_segredo.limpar();
    m_aberto.clear();
    m_aviso.clear();
    m_erro.clear();
    zerarTexto(m_senhaNova);
    esquecerFicha();
    m_campoSenha = nullptr;
    m_campos.clear();
  }

  void ChavesPagina::fechar() {
    recolher();
    CofreSessao::unica().pendente.reset(); // saiu sem confirmar: não permite
    m_historico.clear();
    m_historicoLido = false;
    m_prazo.stop();
    m_lido = false;
  }

  const CofreEntrada* ChavesPagina::achar(const std::string& id) const {
    for (const auto& i : m_itens) {
      if (i.id == id) {
        return &i;
      }
    }
    return nullptr;
  }

  void ChavesPagina::aplicarEstado(const CofreResposta& r) {
    if (r.falha == "ausente") {
      m_falha = r.falha;
      return;
    }
    m_falha.clear();
    m_existe = r.existe;
    if (!r.aberto) {
      m_prazo.stop();
      zerarTexto(m_passe);
      m_itens.clear();
      m_someSegredo.stop();
      m_segredo.limpar();
      m_aberto.clear();
      esquecerFicha();
      return;
    }
    // o serviço tranca sozinho; a tela confere um segundo depois do prazo e acompanha
    m_prazo.start(std::chrono::seconds(r.falta + 1), [this] {
      m_lido = false;
      refazer();
    });
  }

  void ChavesPagina::pedir(std::function<CofreResposta(const CofreCliente&)> trabalho,
                           std::function<void(CofreResposta&)> fim) {
    m_ocupado = true;
    emSegundoPlano<CofreResposta>(
        m_vivo, [cliente = m_cliente, trabalho = std::move(trabalho)] { return trabalho(cliente); },
        [this, fim = std::move(fim), geracao = m_geracao](CofreResposta& r) {
          if (geracao != m_geracao) {
            return;
          }
          m_ocupado = false;
          aplicarEstado(r);
          fim(r);
          refazer();
        }
    );
  }

  // com passe, pede a lista (que também diz se já trancou); sem ele, só o estado
  void ChavesPagina::reler() {
    pedir([passe = m_passe](const CofreCliente& c) { return passe.empty() ? c.estado() : c.listar(passe); },
          [this](CofreResposta& r) {
            m_lido = true;
            if (r.ok() && !m_passe.empty()) {
              m_itens = std::move(r.itens);
            } else if (r.falha == "trancado") {
              zerarTexto(m_passe); // aberto por outra tela: o nosso passe já não vale
            }
          });
  }

  void ChavesPagina::preencher(Flex& pagina, const std::string& tipo, float escala) {
    m_escala = escala;
    m_tipo = tipo;
    m_campoSenha = nullptr;
    m_campos.clear();
    const float s = escala;
    if (!m_lido) {
      if (!m_ocupado) {
        reler();
      }
      pagina.addChild(padroes::ficha("key", "Lendo o cofre…", "", s));
      return;
    }
    if (m_falha == "ausente") {
      pagina.addChild(padroes::ficha("key", "O serviço do Cofre não respondeu", "Nada foi perdido: o cofre fica no disco.",
                                     s, padroes::Tom::Atencao));
      auto f = fileira(s);
      f->addChild(botao("Tentar de novo", true, s, [this] {
        m_lido = false;
        refazer();
      }));
      pagina.addChild(std::move(f));
      return;
    }
    if (m_passe.empty()) {
      telaSenha(pagina);
      return;
    }
    estadoAberto(pagina);
    if (!m_aviso.empty()) {
      pagina.addChild(padroes::aviso(padroes::Tom::Feito, m_aviso, "", s));
    }
    if (!m_erro.empty() && !m_ficha) {
      pagina.addChild(padroes::aviso(padroes::Tom::Erro, m_erro, "", s));
    }
    if (m_tipo == "historico") {
      telaHistorico(pagina);
    } else if (m_ficha) {
      telaFicha(pagina);
    } else if (const auto* item = achar(m_aberto); item != nullptr) {
      m_apagando ? telaApagar(pagina, *item) : telaItem(pagina, *item);
    } else {
      telaLista(pagina);
    }
  }

  void ChavesPagina::estadoAberto(Flex& pagina) {
    const float s = m_escala;
    auto k = central::cartao(s);
    auto l = central::linha("Cofre aberto", "Tranca após 5 min sem uso ou com a tela", s);
    l->addChild(botao("Guardar uma cópia", false, s, [this] { guardarCopia(); }, !m_ocupado));
    l->addChild(botao("Trancar agora", false, s, [this] { trancar(); }));
    k->addChild(std::move(l));
    pagina.addChild(std::move(k));
  }

  void ChavesPagina::telaSenha(Flex& pagina) {
    const float s = m_escala;
    const auto& pendente = CofreSessao::unica().pendente;
    const char* titulo = m_pedeAntiga ? "A senha do computador mudou" : m_existe ? "Cofre trancado" : "Crie o seu cofre";
    const char* detalhe = m_pedeAntiga
        ? "O cofre ainda usa a senha anterior. Digite a antiga uma vez, e ele passa para a nova."
        : m_existe ? "Abre com a senha do computador."
                   : "Suas chaves e senhas ficam num arquivo cifrado com a senha do computador. Sem ela, ninguém abre; "
                     "por isso, não a esqueça.";
    auto k = pendente && !m_pedeAntiga
        ? cartaoComTitulo("Deixar " + pendente->frase + "?",
                          pendente->decisao == "sempre" ? "Confirme com a senha do computador. Ele não vai mais perguntar."
                                                        : "Confirme com a senha do computador. Vale só para esta vez.",
                          s)
        : cartaoComTitulo(titulo, detalhe, s);
    k->addChild(ui::input({.out = &m_campoSenha,
                           .placeholder = m_pedeAntiga ? "Senha antiga do computador" : "Senha do computador",
                           .fontSize = e::tCorpo * s, .controlHeight = 32 * s, .passwordMode = true,
                           .enabled = !m_ocupado, .onSubmit = [this](const std::string&) { enviarSenha(); }}));
    if (!m_erro.empty()) {
      k->addChild(texto(m_erro, s, e::erro()));
    }
    auto f = fileira(s);
    f->addChild(botao(m_ocupado ? "Conferindo…" : pendente ? "Confirmar" : m_existe ? "Abrir" : "Criar o cofre", true, s,
                      [this] { enviarSenha(); }, !m_ocupado));
    if (m_pedeAntiga) {
      f->addChild(botao("Cancelar", false, s, [this] {
        recolher();
        refazer();
      }));
    }
    k->addChild(std::move(f));
    pagina.addChild(std::move(k));
    if (!m_ocupado) {
      focar(m_campoSenha);
    }
  }

  void ChavesPagina::focar(Input* campo) {
    DeferredCall::callLater([vivo = std::weak_ptr<bool>(m_vivo), geracao = m_geracao, campo, area = campo->inputArea(),
                             this] {
      if (!vivo.expired() && geracao == m_geracao && campo == m_campoSenha) {
        PanelManager::instance().focusArea(area);
      }
    });
  }

  void ChavesPagina::enviarSenha() {
    if (m_ocupado || m_campoSenha == nullptr || m_campoSenha->value().empty()) {
      return;
    }
    auto senha = std::make_shared<std::string>(m_campoSenha->value());
    auto& noCampo = const_cast<std::string&>(m_campoSenha->value());
    sodium_memzero(noCampo.data(), noCampo.size());
    m_campoSenha->setValue("");
    m_erro.clear();
    if (m_pedeAntiga) {
      pedir(
          [senha, nova = m_senhaNova](const CofreCliente& c) {
            auto r = c.trocarSenha(*senha, nova);
            zerarTexto(*senha);
            return r;
          },
          [this](CofreResposta& r) { entrar(r); }
      );
      refazer();
      return;
    }
    // o cofre confere a senha sozinho; o sistema só entra para criar, ou para saber se a senha do computador mudou
    auto doComputador = std::make_shared<bool>(false);
    pedir(
        [senha, doComputador, existe = m_existe](const CofreCliente& c) {
          const auto confere = [&] {
            const PamAuthenticator::Messages m{.startFailed = "", .userUnavailable = "", .authenticationFailed = ""};
            return PamAuthenticator().authenticateCurrentUser(*senha, m).success;
          };
          if (existe) {
            auto r = c.abrir(*senha);
            *doComputador = r.falha == "senha_errada" && confere();
            return r;
          }
          if (confere()) {
            return c.criar(*senha);
          }
          CofreResposta r;
          r.falha = "senha_errada";
          return r;
        },
        [this, senha, doComputador](CofreResposta& r) {
          if (*doComputador) {
            m_pedeAntiga = true;
            m_senhaNova = *senha;
          } else {
            entrar(r);
          }
          zerarTexto(*senha);
        }
    );
    refazer();
  }

  void ChavesPagina::entrar(CofreResposta& r) {
    if (!r.ok()) {
      m_erro = ChavesLogica::frase(r.falha, r.espera);
      return;
    }
    m_passe = r.passe;
    zerarTexto(r.passe);
    m_pedeAntiga = false;
    zerarTexto(m_senhaNova);
    m_lido = false; // relê já com o passe
    cumprirPendente();
  }

  void ChavesPagina::cumprirPendente() {
    auto& pendente = CofreSessao::unica().pendente;
    if (!pendente) {
      return;
    }
    const auto p = *std::exchange(pendente, std::nullopt);
    DeferredCall::callLater([this, vivo = std::weak_ptr<bool>(m_vivo), p] {
      if (vivo.expired()) {
        return;
      }
      pedir([passe = m_passe, p](const CofreCliente& c) { return c.decidir(passe, p.pedido, p.decisao); },
            [this, p](CofreResposta& r) {
              m_lido = false;
              if (r.ok()) {
                m_aviso = "Permitido: " + p.frase + (p.decisao == "sempre" ? ", sempre." : ", desta vez.");
              } else {
                m_erro = ChavesLogica::frase(r.falha == "nao_achei" ? "pedido_velho" : r.falha, r.espera);
              }
            });
    });
  }

  void ChavesPagina::trancar() {
    recolher();
    pedir([](const CofreCliente& c) { return c.trancar(); }, [](CofreResposta&) {});
  }

  void ChavesPagina::telaLista(Flex& pagina) {
    const float s = m_escala;
    const bool chaves = m_tipo == "chave";
    auto k = central::cartao(s);
    for (const auto& i : m_itens) {
      if (i.tipo != m_tipo) {
        continue;
      }
      auto linha = central::linha(i.nome, i.ultimoUso > 0 ? ChavesLogica::uso(i) : ChavesLogica::subtitulo(i), s);
      linha->addChild(botao(i.tipo == "app" ? "Copiar crachá" : "Copiar", false, s,
                            [this, id = i.id] { revelar(id, true); }, !m_ocupado));
      linha->addChild(botao("Abrir", false, s, [this, id = i.id] {
        m_aviso.clear();
        m_erro.clear();
        m_aberto = id;
        refazer();
      }));
      k->addChild(std::move(linha));
      k->addChild(fio());
    }
    const bool apps = m_tipo == "app";
    auto nova = central::linha(apps ? "Novo app" : chaves ? "Nova chave" : "Nova senha",
                               apps       ? "Ganha um crachá, que ele usa no lugar da chave"
                                   : chaves ? "OpenRouter, GitHub, Cloudflare…"
                                            : "Site, app ou rede",
                               s);
    nova->addChild(botao("Adicionar", true, s, [this] {
      m_aviso.clear();
      m_erro.clear();
      m_ficha = Ficha{};
      m_ficha->item.tipo = m_tipo;
      m_ficha->mudaValor = m_tipo != "app"; // o crachá é sorteado pelo cofre
      refazer();
    }));
    k->addChild(std::move(nova));
    pagina.addChild(std::move(k));
  }

  void ChavesPagina::telaItem(Flex& pagina, const CofreEntrada& item) {
    const float s = m_escala;
    const bool aVista = !m_segredo.vazio();
    auto k = cartaoComTitulo(item.nome, ChavesLogica::subtitulo(item), s);
    if (aVista) {
      k->addChild(texto(std::string(m_segredo.texto()), s, central::cobreA()));
    } else {
      k->addChild(texto("••••••••••••", s, central::terciario()));
    }
    auto ver = fileira(s);
    ver->addChild(botao(aVista ? "Ocultar" : "Mostrar", false, s, [this, aVista, id = item.id] {
      if (aVista) {
        ocultar();
      } else {
        revelar(id, false);
      }
    }, !m_ocupado));
    ver->addChild(botao("Copiar", true, s, [this, id = item.id] { revelar(id, true); }, !m_ocupado));
    k->addChild(std::move(ver));
    if (!item.nota.empty()) {
      k->addChild(fio());
      k->addChild(texto(item.nota, s, e::tinta2()));
    }
    pagina.addChild(std::move(k));
    if (item.tipo == "chave") {
      quemPodeUsar(pagina, item);
    } else if (item.tipo == "app") {
      oQueUsa(pagina, item);
    }

    const auto mudar = [this, item](bool valor) {
      m_segredo.limpar();
      m_aviso.clear();
      m_erro.clear();
      m_ficha = Ficha{.item = item, .valor = {}, .limite = item.limite > 0 ? std::to_string(item.limite) : "", .mudaValor = valor, .aVista = false};
      refazer();
    };
    auto acoes = fileira(s);
    acoes->addChild(botao("Voltar", false, s, [this] {
      recolher();
      refazer();
    }));
    if (m_tipo != "app") {
      acoes->addChild(botao(m_tipo == "chave" ? "Trocar a chave" : "Trocar a senha", false, s, [mudar] { mudar(true); }));
    }
    acoes->addChild(botao("Editar", false, s, [mudar] { mudar(false); }));
    acoes->addChild(botao("Apagar", false, s, [this] {
      ocultar();
      m_apagando = true;
      refazer();
    }));
    pagina.addChild(std::move(acoes));
  }

  void ChavesPagina::telaApagar(Flex& pagina, const CofreEntrada& item) {
    const float s = m_escala;
    auto k = cartaoComTitulo("Apagar “" + item.nome + "”?",
                             m_tipo == "app"
                                 ? "O crachá dele para de valer na hora. As chaves continuam no cofre."
                                 : m_tipo == "chave"
                                 ? "Sai do cofre e não volta. No site do serviço ela continua valendo até você revogar lá."
                                 : "Sai do cofre e não volta. A conta no site continua existindo.",
                             s);
    auto f = fileira(s);
    // o destaque fica no Cancelar, como na janela de desligar
    f->addChild(botao("Cancelar", true, s, [this] {
      m_apagando = false;
      refazer();
    }));
    f->addChild(botao(m_ocupado ? "Apagando…" : "Apagar", false, s, [this, id = item.id, nome = item.nome] {
      pedir([passe = m_passe, id](const CofreCliente& c) { return c.apagar(passe, id); },
            [this, nome](CofreResposta& r) {
              m_apagando = false;
              if (!r.ok()) {
                m_erro = ChavesLogica::frase(r.falha, r.espera);
                return;
              }
              m_aberto.clear();
              m_aviso = "“" + nome + "” saiu do cofre.";
              m_lido = false;
            });
      refazer();
    }, !m_ocupado));
    k->addChild(std::move(f));
    pagina.addChild(std::move(k));
  }

  void ChavesPagina::andar(std::size_t de, int passo) {
    if (m_campos.empty()) {
      return;
    }
    const auto n = static_cast<int>(m_campos.size());
    m_campoSenha = m_campos[static_cast<std::size_t>((static_cast<int>(de) + passo + n) % n)];
    focar(m_campoSenha);
  }

  std::function<bool(std::uint32_t, std::uint32_t)> ChavesPagina::teclas(std::size_t n) {
    return [this, n](std::uint32_t tecla, std::uint32_t) {
      if (tecla != XKB_KEY_Tab && tecla != XKB_KEY_ISO_Left_Tab) {
        return false;
      }
      andar(n, tecla == XKB_KEY_Tab ? 1 : -1);
      return true;
    };
  }

  void ChavesPagina::campo(Flex& linha, const std::string& rotulo, std::string& (*qual)(Ficha&),
                           const std::string& exemplo) {
    const float s = m_escala;
    const std::size_t n = m_campos.size();
    Input* entrada = nullptr;
    linha.addChild(ui::column(
        {.align = FlexAlign::Stretch, .gap = e::rColado * s, .flexGrow = 1.0F},
        ui::label({.text = rotulo, .fontSize = e::tLegenda * s, .color = central::terciario()}),
        ui::input({.out = &entrada, .value = qual(*m_ficha), .placeholder = exemplo, .fontSize = e::tCorpo * s,
                   .controlHeight = 32 * s, .enabled = !m_ocupado,
                   .onChange = [this, qual](const std::string& t) {
                     if (m_ficha) {
                       qual(*m_ficha) = t;
                     }
                   },
                   .onSubmit = [this, n](const std::string&) { n + 1 < m_campos.size() ? andar(n, 1) : guardar(); },
                   .onKeyEvent = teclas(n),
                   // adiado: o campo também perde o foco quando a página está sendo desfeita
                   .onFocusLoss = [this] {
                     DeferredCall::callLater([this, vivo = std::weak_ptr<bool>(m_vivo)] {
                       if (!vivo.expired()) {
                         sugerirEndereco();
                       }
                     });
                   }})));
    m_campos.push_back(entrada);
  }

  void ChavesPagina::telaFicha(Flex& pagina) {
    const float s = m_escala;
    const bool chave = m_tipo == "chave";
    auto& f = *m_ficha;
    const bool nova = f.item.id.empty();
    auto k = cartaoComTitulo(nova ? (m_tipo == "app" ? "Novo app" : chave ? "Nova chave" : "Nova senha")
                                 : (f.mudaValor ? "Trocar “" : "Editar “") + f.item.nome + "”",
                             "", s);
    const auto dupla = [&] { return ui::row({.align = FlexAlign::Start, .gap = e::rBloco * s}); };
    std::size_t focado = 0;
    // trocar só o valor não mostra o resto; editar não mostra o valor
    if (nova || !f.mudaValor) {
      auto l1 = dupla();
      auto l2 = dupla();
      const auto nome = [](Ficha& x) -> std::string& { return x.item.nome; };
      const auto site = [](Ficha& x) -> std::string& { return x.item.site; };
      const auto nota = [](Ficha& x) -> std::string& { return x.item.nota; };
      if (m_tipo == "app") {
        campo(*l1, "Nome do app", nome, "Ex.: Huginn");
        campo(*l1, "Nota", nota, "Opcional");
      } else if (chave) {
        campo(*l1, "Nome", nome, "Ex.: OpenRouter");
        campo(*l1, "Endereço da API", [](Ficha& x) -> std::string& { return x.item.endereco; }, "https://… (só para lá ela vai)");
        campo(*l2, "Limite de chamadas por dia", [](Ficha& x) -> std::string& { return x.limite; }, "Vazio = sem limite");
        campo(*l2, "Nota", nota, "Opcional");
      } else {
        campo(*l1, "Nome", nome, "Ex.: Wi-Fi de casa");
        campo(*l1, "Usuário", [](Ficha& x) -> std::string& { return x.item.usuario; }, "Opcional");
        campo(*l2, "Site", site, "Opcional");
        campo(*l2, "Nota", nota, "Opcional");
      }
      k->addChild(std::move(l1));
      k->addChild(std::move(l2));
    }
    if (f.mudaValor) {
      Input* valor = nullptr;
      auto linha = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s});
      linha->addChild(ui::input({.out = &valor, .value = f.valor, .placeholder = chave ? "Cole a chave aqui" : "Senha",
                                 .fontSize = e::tCorpo * s, .controlHeight = 32 * s, .passwordMode = true,
                                 .enabled = !m_ocupado, .flexGrow = 1.0F,
                                 .onChange = [this](const std::string& t) {
                                   if (m_ficha) {
                                     zerarTexto(m_ficha->valor);
                                     m_ficha->valor = t;
                                   }
                                 },
                                 .onSubmit = [this](const std::string&) { guardar(); },
                                 .onKeyEvent = teclas(m_campos.size()),
                                 .configure = [ver = f.aVista](Input& i) { i.setPasswordRevealed(ver); }}));
      linha->addChild(botao(f.aVista ? "Ocultar" : "Mostrar", false, s, [this] {
        if (m_ficha) {
          m_ficha->aVista = !m_ficha->aVista;
          refazer();
        }
      }));
      if (!chave) {
        linha->addChild(botao("Gerar senha forte", false, s, [this] { gerar(); }, !m_ocupado));
      }
      k->addChild(ui::column({.align = FlexAlign::Stretch, .gap = e::rColado * s},
                             ui::label({.text = chave ? "Chave" : "Senha", .fontSize = e::tLegenda * s,
                                        .color = central::terciario()}),
                             std::move(linha)));
      m_campos.push_back(valor);
      if (!f.item.nome.empty()) {
        focado = m_campos.size() - 1; // nome já dado: o que falta é o valor
      }
    }
    if (!m_erro.empty()) {
      k->addChild(texto(m_erro, s, e::erro())); // junto dos botões, sem empurrar a ficha
    }
    if (!m_ocupado) {
      andar(focado, 0);
    }
    auto botoes = fileira(s);
    botoes->addChild(botao(m_ocupado ? "Guardando…" : "Guardar", true, s, [this] { guardar(); }, !m_ocupado));
    botoes->addChild(botao("Cancelar", false, s, [this] {
      m_erro.clear();
      esquecerFicha();
      refazer();
    }));
    k->addChild(std::move(botoes));
    pagina.addChild(std::move(k));
  }

  // sem endereço nenhum app usa a chave; nos serviços conhecidos ele sai do nome
  void ChavesPagina::sugerirEndereco() {
    if (!m_ficha || m_tipo != "chave" || m_ficha->mudaValor != m_ficha->item.id.empty() || !m_ficha->item.endereco.empty()) {
      return;
    }
    m_ficha->item.endereco = ChavesLogica::enderecoConhecido(m_ficha->item.nome);
    if (m_campos.size() > 1 && !m_ficha->item.endereco.empty()) {
      m_campos[1]->setValue(m_ficha->item.endereco);
    }
  }

  void ChavesPagina::quemPodeUsar(Flex& pagina, const CofreEntrada& chave) {
    const float s = m_escala;
    pagina.addChild(central::rotulo("Quem pode usar", s));
    auto k = central::cartao(s);
    if (chave.endereco.empty()) {
      k->addChild(central::linha("Nenhum app, por enquanto", "Em Editar, ponha o endereço da API: a chave só vai para lá", s));
      pagina.addChild(std::move(k));
      return;
    }
    bool algum = false;
    for (const auto& app : m_itens) {
      if (app.tipo != "app") {
        continue;
      }
      const auto regra = chave.regras.contains(app.id) ? chave.regras.at(app.id) : std::string("nunca");
      auto linha = central::linha(app.nome, "", s);
      for (const auto& [id, nome] : {std::pair{"sempre", "Sempre"}, {"pedir", "Pedir"}, {"nunca", "Nunca"}}) {
        linha->addChild(botao(nome, regra == id, s, [this, chave = chave.id, app = app.id, id, regra] {
          if (regra != id) {
            mudarRegra(chave, app, id);
          }
        }, !m_ocupado));
      }
      if (std::exchange(algum, true)) {
        k->addChild(fio());
      }
      k->addChild(std::move(linha));
    }
    if (algum) {
      k->addChild(fio());
    }
    k->addChild(central::linha(algum ? "Qualquer outro app: nunca" : "Nenhum app cadastrado",
                               algum ? ChavesLogica::uso(chave) : "Cadastre na aba Apps e volte aqui", s));
    k->addChild(fio());
    k->addChild(central::linha("Endereço para os apps", "http://127.0.0.1:8799/" + chave.apelido, s));
    pagina.addChild(std::move(k));
  }

  void ChavesPagina::oQueUsa(Flex& pagina, const CofreEntrada& app) {
    const float s = m_escala;
    pagina.addChild(central::rotulo("Chaves que ele usa", s));
    auto k = central::cartao(s);
    bool alguma = false;
    for (const auto& c : m_itens) {
      const auto r = c.regras.find(app.id);
      if (c.tipo != "chave" || r == c.regras.end() || r->second == "nunca") {
        continue;
      }
      if (std::exchange(alguma, true)) {
        k->addChild(fio());
      }
      auto linha = central::linha(c.nome, "http://127.0.0.1:8799/" + c.apelido, s);
      linha->addChild(texto(r->second == "sempre" ? "Sempre" : "Pede antes", s, central::cobreA()));
      k->addChild(std::move(linha));
    }
    if (!alguma) {
      k->addChild(central::linha("Nenhuma ainda", "Abra uma chave e escolha Sempre ou Pedir para este app", s));
    }
    pagina.addChild(std::move(k));
  }

  void ChavesPagina::mudarRegra(const std::string& chave, const std::string& app, const std::string& regra) {
    m_aviso.clear();
    m_erro.clear();
    pedir([passe = m_passe, chave, app, regra](const CofreCliente& c) { return c.regra(passe, chave, app, regra); },
          [this](CofreResposta& r) {
            m_erro = ChavesLogica::frase(r.falha, r.espera);
            m_lido = false;
            m_historicoLido = false;
          });
  }

  void ChavesPagina::telaHistorico(Flex& pagina) {
    const float s = m_escala;
    if (!m_historicoLido) {
      if (!m_ocupado) {
        pedir([passe = m_passe](const CofreCliente& c) { return c.historico(passe); }, [this](CofreResposta& r) {
          m_historicoLido = true;
          m_historico = std::move(r.historico);
        });
      }
      pagina.addChild(padroes::ficha("key", "Lendo o histórico…", "", s));
      return;
    }
    auto k = central::cartao(s);
    if (m_historico.empty()) {
      k->addChild(central::linha("Nada ainda", "Aqui aparece cada vez que um app usar uma chave, ou for impedido", s));
    }
    std::size_t n = 0;
    for (const auto& e : m_historico) {
      if (n++ > 0) {
        k->addChild(fio());
      }
      auto linha = central::linha(ChavesLogica::evento(e), e.detalhe, s);
      linha->addChild(texto(ChavesLogica::hora(e.quando), s, central::terciario()));
      k->addChild(std::move(linha));
      if (n == 50) {
        break; // o resto só pesa a tela
      }
    }
    pagina.addChild(std::move(k));
  }

  void ChavesPagina::guardar() {
    if (m_ocupado || !m_ficha) {
      return;
    }
    if (m_ficha->mudaValor && m_tipo == "chave") {
      ChavesLogica::aparar(m_ficha->valor); // chave colada costuma vir com espaço ou quebra na ponta
    }
    sugerirEndereco();
    m_ficha->item.limite = ChavesLogica::limite(m_ficha->limite);
    if (!m_ficha->limite.empty() && m_ficha->item.limite == 0) {
      m_erro = "O limite é um número, como 200. Deixe vazio para não ter limite.";
      refazer();
      return;
    }
    m_erro = ChavesLogica::falta(m_ficha->item, m_ficha->mudaValor, m_ficha->valor);
    if (!m_erro.empty()) {
      refazer();
      return;
    }
    auto valor = std::make_shared<std::string>(m_ficha->valor);
    pedir(
        [passe = m_passe, item = m_ficha->item, muda = m_ficha->mudaValor, valor](const CofreCliente& c) {
          auto r = item.tipo == "app" && item.id.empty() ? c.novoApp(passe, item.nome)
                                                         : c.guardar(passe, item, muda ? valor.get() : nullptr);
          zerarTexto(*valor);
          return r;
        },
        [this](CofreResposta& r) {
          if (!r.ok()) {
            m_erro = ChavesLogica::frase(r.falha, r.espera);
            return;
          }
          if (m_ficha) {
            m_aviso = "“" + m_ficha->item.nome + (m_tipo == "app" ? "” guardado. Agora diga quais chaves ele pode usar." : "” guardada.");
          }
          esquecerFicha();
          m_aberto.clear();
          m_lido = false;
        }
    );
    refazer();
  }

  void ChavesPagina::gerar() {
    pedir([](const CofreCliente& c) { return c.gerar(kTamanhoGerado); },
          [this](CofreResposta& r) {
            if (r.ok() && m_ficha) {
              zerarTexto(m_ficha->valor);
              m_ficha->valor = r.valor.texto();
              m_ficha->aVista = true;
            }
          });
  }

  void ChavesPagina::revelar(const std::string& id, bool copiar) {
    m_aviso.clear();
    m_erro.clear();
    pedir([passe = m_passe, id](const CofreCliente& c) { return c.revelar(passe, id); },
          [this, copiar](CofreResposta& r) {
            if (!r.ok()) {
              m_erro = ChavesLogica::frase(r.falha, r.espera);
            } else if (copiar) {
              if (m_copia.copiar(r.valor.texto())) {
                m_aviso = "Copiado. Sai da área de transferência em 30 segundos.";
              } else {
                m_erro = "Não deu para copiar.";
              }
            } else {
              m_segredo = std::move(r.valor);
              m_someSegredo.start(kSomeSegredo, [this] { ocultar(); });
            }
          });
  }

  void ChavesPagina::ocultar() {
    m_someSegredo.stop();
    if (!m_segredo.vazio()) {
      m_segredo.limpar();
      refazer();
    }
  }

  void ChavesPagina::guardarCopia() {
    m_aviso.clear();
    m_erro.clear();
    auto onde = std::make_shared<std::string>();
    pedir(
        [passe = m_passe, onde](const CofreCliente& c) {
          auto r = c.copia(passe);
          if (r.ok()) {
            *onde = ChavesLogica::gravarCopia(r.copia);
          }
          return r;
        },
        [this, onde](CofreResposta& r) {
          if (!r.ok()) {
            m_erro = ChavesLogica::frase(r.falha, r.espera);
          } else if (onde->empty()) {
            m_erro = "Não deu para gravar a cópia em Documentos.";
          } else {
            m_aviso = "Cópia cifrada em " + *onde + ". Leve para um pendrive ou para o Drive.";
          }
        }
    );
    refazer();
  }

} // namespace norvald
