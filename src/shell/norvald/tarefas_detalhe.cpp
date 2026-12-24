// O detalhe da tarefa, num painel à direita: título, notas, data, hora, prioridade, lista, etiquetas e subtarefas.
#include "shell/norvald/tarefas_janela.h"

#include "net/url_open.h"
#include "render/core/render_styles.h"
#include "shell/norvald/google_tarefas.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/norvald_paletas.h"
#include "shell/norvald/tarefas_datas.h"
#include "shell/norvald/tarefas_marcas.h"
#include "shell/norvald/tarefas_pecas.h"
#include "ui/builders.h"

#include <algorithm>
#include <format>

namespace e = norvald::estilo;
namespace tf = norvald::tarefas;
namespace pecas = norvald::tarefas::pecas;

void NorvaldTarefasJanela::refazerDetalhe() {
  m_sujoDetalhe = false;
  if (m_detalheId.empty() || m_servico == nullptr) return;
  const norvald::Tarefa* t = tarefa(m_detalheId);
  if (t == nullptr) {
    fecharDetalhe(); // sumiu no Google ou foi apagada
    return;
  }
  // quem está escrevendo no painel não perde o cursor por causa de uma releitura
  if (m_detCorpo != nullptr) {
    const InputArea* foco = m_entrada.focusedArea();
    if (foco != nullptr && foco->capturesAllKeys() && focoDentro(m_detCorpo)) {
      m_sujoDetalhe = true; // tenta de novo no próximo quadro
      return;
    }
  }
  const float s = escala();

  if (m_det == nullptr) {
    auto painel = ui::node({});
    painel->addChild(ui::box({.configure = [](Box& b) {
      b.setStyle(RoundedRectStyle{.fill = e::corVidro(1.0F)});
    }}));
    painel->addChild(ui::inputArea({})); // o clique no painel não atravessa para a lista
    painel->addChild(ui::row({.align = FlexAlign::Stretch, .gap = 0.0F}));
    m_det = m_cena->addChild(std::move(painel));
    m_det->setZIndex(1);
    m_detX = 0.0F;
    m_animacoes.animate(
        0.0F, 1.0F, e::msEntrada, Easing::EaseOutCubic,
        [this](float v) {
          m_detX = v;
          if (m_surface != nullptr) m_surface->requestLayout();
        },
        {}, m_det);
  }
  auto* raiz = static_cast<Flex*>(m_det->children().back().get());
  limpar(raiz);
  m_detCorpo = raiz;
  raiz->addChild(ui::box({.fill = e::linhaForte(), .width = 1.0F}));
  auto corpo = ui::column({.align = FlexAlign::Stretch, .gap = 0.0F, .flexGrow = 1.0F});

  const std::string id = t->id;
  const std::string listaId = t->listaId;
  const std::string notas = t->notas;
  const std::string titulo = t->titulo;
  const std::string vence = t->vence;
  const auto marcas = tf::lerMarcas(notas);
  const std::string hoje = tf::hojeIso();
  const bool feita = t->feita;

  const auto editar = [this, listaId, id](const tf::api::Edicao& ed) { m_servico->editar(listaId, id, ed); };
  // as notas são relidas na hora de salvar: outra mudança (hora, prioridade) pode ter chegado antes
  const auto trocarMarcas = [this, listaId, id](const std::function<void(tf::Marcas&, std::string&)>& mudar) {
    const norvald::Tarefa* atual = tarefa(id);
    if (atual == nullptr) return;
    auto m = tf::lerMarcas(atual->notas);
    std::string texto = tf::textoDasNotas(atual->notas);
    const auto antes = std::pair{m, texto};
    mudar(m, texto);
    if (antes == std::pair{m, texto}) return;
    m_servico->trocarNotas(listaId, id, tf::escreverNotas(atual->notas, texto, m));
  };

  // cabeçalho: lista, anterior, próxima, apagar, fechar
  auto cab = ui::row({.align = FlexAlign::Center, .gap = e::rColado * s, .paddingV = e::rGrupo * s,
                      .paddingH = e::rBloco * s});
  cab->addChild(pecas::texto("# " + nomeDaLista(listaId), e::tCorpo * s, e::tinta2(), 1, 1.0F));
  cab->addChild(pecas::iconeBotao("chevron-up", s, [this] { selecionar(-1); }));
  cab->addChild(pecas::iconeBotao("chevron-down", s, [this] { selecionar(1); }));
  cab->addChild(pecas::iconeBotao("trash", s, [this, id] { apagar(id); }, !feita));
  cab->addChild(pecas::iconeBotao("x", s, [this] { fecharDetalhe(); }));
  corpo->addChild(std::move(cab));
  corpo->addChild(pecas::fio());

  auto colunas = ui::row({.align = FlexAlign::Stretch, .gap = 0.0F, .flexGrow = 1.0F});

  // esquerda: o que é a tarefa
  auto rolaEsq = ui::scrollView({.state = &m_rolaDetalhe, .scrollbarVisible = true, .viewportPaddingH = 0.0F,
                                 .viewportPaddingV = 0.0F, .flexGrow = 1.0F});
  Flex* esq = rolaEsq->content();
  esq->setAlign(FlexAlign::Stretch);
  esq->setGap(e::rGrupo * s);
  esq->setPadding(e::rBloco * s, e::rBloco * s);

  auto linhaTitulo = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s});
  linhaTitulo->addChild(pecas::circulo(marcas.prioridade, feita, s, [this, id] { concluir(id); }));
  Input* campoTitulo = nullptr;
  linhaTitulo->addChild(ui::input({.out = &campoTitulo, .value = titulo, .placeholder = "Título",
                                   .fontSize = e::tTitulo * s, .controlHeight = e::alturaBotao * s,
                                   .frameVisible = false, .flexGrow = 1.0F,
                                   .onSubmit = [this](const std::string&) { m_entrada.setFocus(nullptr); }}));
  campoTitulo->setOnFocusLoss([this, campoTitulo, editar, titulo] {
    const std::string novo = campoTitulo->value();
    if (!novo.empty() && novo != titulo) {
      tf::api::Edicao ed;
      ed.titulo = novo;
      editar(ed);
    }
  });
  esq->addChild(std::move(linhaTitulo));

  const auto rotulo = [&](Flex& onde, const char* nome) {
    onde.addChild(ui::label({.text = nome, .fontSize = e::tLegenda * s, .color = e::tinta3()}));
  };
  if (norvald::tarefas::ehOrigem(t->origem)) {
    auto linha = ui::row({.justify = FlexJustify::Start});
    const std::string origem = t->origem;
    // o abridor padrão do sistema resolve o norvald://; a casca não interpreta o link
    linha->addChild(pecas::chip("Abrir origem", false, s, [origem] { (void)net::openInBrowser(origem); }, "external-link"));
    esq->addChild(std::move(linha));
  }
  rotulo(*esq, "Notas");
  Input* campoNotas = nullptr;
  const std::string textoNotas = tf::textoDasNotas(notas);
  esq->addChild(ui::input({.out = &campoNotas, .placeholder = "Descrição", .fontSize = e::tCorpo * s,
                           .height = 120 * s, .configure = [&textoNotas](Input& i) {
                             i.setMultiline(true);
                             i.setValue(textoNotas);
                           }}));
  campoNotas->setOnSubmit([this](const std::string&) { m_entrada.setFocus(nullptr); });
  campoNotas->setOnFocusLoss([campoNotas, trocarMarcas] {
    const std::string novo = campoNotas->value();
    trocarMarcas([&novo](tf::Marcas&, std::string& texto) { texto = novo; });
  });

  const auto filhas = tf::subtarefasDe(m_servico->tarefas(), id);
  if (t->pai.empty()) {
    const auto feitas = std::ranges::count_if(filhas, [](const norvald::Tarefa* f) { return f->feita; });
    esq->addChild(ui::row({.height = e::rGrupo * s}));
    esq->addChild(pecas::texto(filhas.empty() ? std::string("Subtarefas")
                                              : std::format("Subtarefas {}/{}", feitas, filhas.size()),
                               e::tLegenda * s, e::tinta3()));
    for (const auto* f : filhas) {
      const std::string fid = f->id;
      auto linha = ui::row({.align = FlexAlign::Center, .gap = e::rGrupo * s, .paddingV = e::rColado * s});
      linha->addChild(pecas::circulo(tf::lerMarcas(f->notas).prioridade, f->feita, s, [this, fid] { concluir(fid); }));
      linha->addChild(pecas::texto(f->titulo, e::tCorpo * s, f->feita ? e::tinta3() : e::tinta(), 2, 1.0F));
      esq->addChild(std::move(linha));
    }
    if (!feita) {
      esq->addChild(ui::input({.placeholder = "Adicionar subtarefa (Enter)", .fontSize = e::tCorpo * s,
                               .controlHeight = e::alturaBotao * s,
                               .onSubmit = [this, listaId, id](const std::string& nome) {
                                 const std::string n = nome;
                                 m_entrada.setFocus(nullptr);
                                 m_servico->criar(listaId, n, {}, {}, id);
                               }}));
    }
  }
  colunas->addChild(std::move(rolaEsq));
  colunas->addChild(ui::box({.fill = e::linha(), .width = 1.0F}));

  // direita: quando, o quanto aperta e onde está
  auto rolaDir = ui::scrollView({.scrollbarVisible = false, .viewportPaddingH = 0.0F, .viewportPaddingV = 0.0F,
                                 .fill = e::navHover(), .width = 210 * s});
  Flex* dir = rolaDir->content();
  dir->setAlign(FlexAlign::Stretch);
  dir->setGap(e::rGrupo * s);
  dir->setPadding(e::rBloco * s, e::rGrupo * s);
  const auto grupo = [&](const char* nome) {
    dir->addChild(pecas::fio());
    rotulo(*dir, nome);
  };
  const auto fila = [&] { return ui::row({.align = FlexAlign::Center, .wrap = true, .gap = e::rColado * s}); };

  rotulo(*dir, "Data");
  Input* campoData = nullptr;
  dir->addChild(ui::input({.out = &campoData,
                           .value = vence.empty() ? std::string{} : std::format("{:02}/{:02}/{}", tf::diaDe(vence),
                                                                                tf::mesDe(vence), tf::anoDe(vence)),
                           .placeholder = "sexta, 15/12…",
                           .fontSize = e::tCorpo * s,
                           .controlHeight = e::alturaBotao * s,
                           .onSubmit = [this, editar, hoje](const std::string& texto) {
                             const auto f = tf::lerFrase(texto, hoje, {});
                             if (!texto.empty() && f.data.empty()) {
                               avisoCurto("Não entendi a data");
                               return;
                             }
                             m_entrada.setFocus(nullptr);
                             tf::api::Edicao ed;
                             ed.vence = f.data;
                             editar(ed);
                           }}));
  if (!vence.empty()) {
    dir->addChild(pecas::texto(tf::rotuloData(vence, hoje), e::tLegenda * s, pecas::corData(vence, hoje)));
  }
  auto datas = fila();
  const auto dataChip = [&](const char* nome, const std::string& iso) {
    datas->addChild(pecas::chip(nome, vence == iso, s, [editar, iso] {
      tf::api::Edicao ed;
      ed.vence = iso;
      editar(ed);
    }));
  };
  dataChip("Hoje", hoje);
  dataChip("Amanhã", tf::somarDias(hoje, 1));
  dataChip("Sem data", "");
  dir->addChild(std::move(datas));

  grupo("Hora");
  Input* campoHora = nullptr;
  dir->addChild(ui::input({.out = &campoHora, .value = marcas.hora, .placeholder = "9h, 14:30…",
                           .fontSize = e::tCorpo * s, .controlHeight = e::alturaBotao * s,
                           .onSubmit = [this, trocarMarcas, hoje](const std::string& texto) {
                             const auto f = tf::lerFrase(texto, hoje, {});
                             if (!texto.empty() && f.hora.empty()) {
                               avisoCurto("Não entendi a hora");
                               return;
                             }
                             m_entrada.setFocus(nullptr);
                             trocarMarcas([&f](tf::Marcas& m, std::string&) { m.hora = f.hora; });
                           }}));

  grupo("Prioridade");
  auto prios = fila();
  for (int p = 1; p <= 4; ++p) {
    prios->addChild(pecas::chip(std::format("P{}", p), marcas.prioridade == p, s, [trocarMarcas, p] {
      trocarMarcas([p](tf::Marcas& m, std::string&) { m.prioridade = p; });
    }));
  }
  dir->addChild(std::move(prios));

  grupo("Lista");
  for (const auto& l : m_servico->listas()) {
    const std::string destino = l.id;
    const bool aqui = destino == listaId;
    auto linha = ui::row({.justify = FlexJustify::Start});
    linha->addChild(pecas::chip(nomeDaLista(destino), aqui, s, [this, listaId, id, destino] {
      m_servico->moverParaLista(listaId, id, destino);
    }, "hash"));
    dir->addChild(std::move(linha));
  }

  grupo("Etiquetas");
  std::string nomes;
  for (const auto& n : marcas.etiquetas) nomes += (nomes.empty() ? "" : " ") + n;
  Input* campoEtq = nullptr;
  dir->addChild(ui::input({.out = &campoEtq, .value = nomes, .placeholder = "lab rua (Enter)",
                           .fontSize = e::tCorpo * s, .controlHeight = e::alturaBotao * s,
                           .onSubmit = [this, trocarMarcas](const std::string& texto) {
                             std::vector<std::string> novas;
                             std::string atual;
                             for (const char c : texto + " ") {
                               if (c == ' ' || c == ',' || c == '@') {
                                 if (!atual.empty()) novas.push_back(atual);
                                 atual.clear();
                               } else {
                                 atual += c;
                               }
                             }
                             m_entrada.setFocus(nullptr);
                             trocarMarcas([&novas](tf::Marcas& m, std::string&) { m.etiquetas = novas; });
                           }}));
  colunas->addChild(std::move(rolaDir));
  corpo->addChild(std::move(colunas));
  raiz->addChild(std::move(corpo));
}
