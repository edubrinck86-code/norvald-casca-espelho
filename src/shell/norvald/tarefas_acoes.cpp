// O que a pessoa faz nas Tarefas: mudar de visão, concluir, apagar, desfazer, compor.
#include "shell/norvald/tarefas_janela.h"

#include "shell/norvald/google_tarefas.h"
#include "shell/norvald/norvald_estilo.h"
#include "shell/norvald/tarefas_datas.h"
#include "shell/norvald/tarefas_marcas.h"
#include "ui/controls/input.h"

#include <algorithm>
#include <format>

namespace e = norvald::estilo;
namespace tf = norvald::tarefas;

const norvald::Tarefa* NorvaldTarefasJanela::tarefa(const std::string& id) const {
  if (m_servico == nullptr || id.empty()) return nullptr;
  for (const auto* origem : {&m_servico->tarefas(), &m_servico->concluidasAntigas()}) {
    const auto it = std::ranges::find(*origem, id, &norvald::Tarefa::id);
    if (it != origem->end()) return &*it;
  }
  return nullptr;
}

std::string NorvaldTarefasJanela::nomeDaLista(const std::string& id) const {
  if (m_servico == nullptr) return {};
  const auto& l = m_servico->listas();
  // a primeira lista do Google é a padrão: é a "Entrada"
  if (!l.empty() && l.front().id == id) return "Entrada";
  const auto it = std::ranges::find(l, id, &norvald::ListaDeTarefas::id);
  return it == l.end() ? std::string{} : it->nome;
}

std::string NorvaldTarefasJanela::listaDaVista() const {
  if (m_servico == nullptr || m_servico->listas().empty()) return {};
  if (m_vista == Vista::Lista) return m_alvo;
  return m_servico->listas().front().id;
}

void NorvaldTarefasJanela::irPara(Vista vista, std::string alvo) {
  m_vista = vista;
  m_alvo = std::move(alvo);
  m_sel.clear();
  m_compor = {};
  m_novaLista = false;
  m_rolaCentro.offset = 0.0F;
  if (vista != Vista::Busca && !m_busca.empty()) {
    m_busca.clear();
    if (m_campoBusca != nullptr) m_campoBusca->setValue("");
  }
  m_entrada.setFocus(nullptr);
  fecharDetalhe();
  sujar(true, true, false);
}

void NorvaldTarefasJanela::concluir(const std::string& id) {
  const auto* t = tarefa(id);
  if (t == nullptr) return;
  if (t->feita) {
    m_servico->concluir(t->listaId, t->id, false);
    avisoCurto("Tarefa reaberta");
    return;
  }
  if (std::ranges::find(m_saindo, id) != m_saindo.end()) return;
  // a linha esmaece antes de sair; o serviço só é chamado no fim
  m_saindo.push_back(id);
  if (const auto it = m_linhas.find(id); it != m_linhas.end()) {
    Node* linha = it->second;
    m_animacoes.animate(1.0F, 0.3F, e::msSaida, Easing::EaseOutCubic,
                        [linha](float v) { linha->setOpacity(v); }, {}, linha);
    if (m_surface != nullptr) m_surface->requestRedraw();
  }
  m_prazoSaida.start(std::chrono::milliseconds(e::msSaida), [this] { efetivarConclusoes(); });
}

void NorvaldTarefasJanela::efetivarConclusoes() {
  m_prazoSaida.stop();
  if (m_saindo.empty() || m_servico == nullptr) return;
  const auto ids = std::move(m_saindo);
  m_saindo.clear();
  std::vector<std::pair<std::string, std::string>> feitas;
  for (const auto& id : ids) {
    if (const auto* t = tarefa(id); t != nullptr) {
      feitas.emplace_back(t->listaId, t->id);
    }
  }
  for (const auto& [lista, id] : feitas) {
    m_servico->concluir(lista, id, true);
  }
  if (std::ranges::find(ids, m_detalheId) != ids.end()) fecharDetalhe();
  if (!aberta()) return;
  avisoCurto(feitas.size() == 1 ? std::string("1 tarefa concluída") : std::format("{} tarefas concluídas", feitas.size()),
             [this, feitas] {
               for (const auto& [lista, id] : feitas) m_servico->concluir(lista, id, false);
             });
}

void NorvaldTarefasJanela::apagar(const std::string& id) {
  const auto* t = tarefa(id);
  if (t == nullptr || t->feita) return;
  selecionar(1);
  if (m_detalheId == id) fecharDetalhe();
  m_servico->apagar(t->listaId, id);
  avisoCurto("Tarefa apagada", [this] { m_servico->desfazerApagar(); });
}

void NorvaldTarefasJanela::avisoCurto(std::string texto, std::function<void()> desfazer) {
  m_aviso = std::move(texto);
  m_desfazer = std::move(desfazer);
  m_sujoAviso = true;
  // some junto com o prazo de desfazer do serviço, nunca depois: o botão não promete o que já foi
  const auto prazo = norvald::GoogleTarefas::kPrazoDesfazer - std::chrono::milliseconds(200);
  m_prazoAviso.start(prazo, [this] {
    m_aviso.clear();
    m_desfazer = {};
    m_sujoAviso = true;
    if (m_surface != nullptr) m_surface->requestLayout();
  });
  if (m_surface != nullptr) m_surface->requestLayout();
}

void NorvaldTarefasJanela::desfazer() {
  if (!m_desfazer) return;
  const auto f = std::move(m_desfazer);
  m_desfazer = {};
  m_aviso.clear();
  m_prazoAviso.stop();
  m_sujoAviso = true;
  f();
  sujar(true, true, true);
}

void NorvaldTarefasJanela::abrirDetalhe(const std::string& id) {
  if (tarefa(id) == nullptr) return;
  // um campo do detalhe anterior ainda em edição salva antes da troca
  if (id != m_detalheId && m_det != nullptr && focoDentro(m_det)) m_entrada.setFocus(nullptr);
  m_sel = id;
  const bool novo = m_det == nullptr || m_detSaindo;
  m_detalheId = id;
  m_rolaDetalhe.offset = 0.0F;
  m_removerDet = m_detSaindo = false;
  if (novo) m_detX = 0.0F;
  sujar(false, true, true);
}

void NorvaldTarefasJanela::fecharDetalhe() {
  if (m_detalheId.empty()) return;
  m_detalheId.clear();
  if (m_det == nullptr) return;
  if (focoDentro(m_det)) m_entrada.setFocus(nullptr);
  m_detSaindo = true;
  m_animacoes.cancelForOwner(m_det);
  m_animacoes.animate(
      m_detX, 0.0F, e::msSaida, Easing::EaseOutCubic,
      [this](float v) {
        m_detX = v;
        if (m_surface != nullptr) m_surface->requestLayout();
      },
      [this] {
        m_removerDet = true;
        if (m_surface != nullptr) m_surface->requestLayout();
      },
      m_det);
  sujar(false, false, false);
}

void NorvaldTarefasJanela::abrirComposicao(const std::string& data) {
  if (m_servico == nullptr || m_servico->listas().empty()) {
    avisoCurto("Ainda não há lista do Google para receber a tarefa");
    return;
  }
  if (m_vista != Vista::Hoje && m_vista != Vista::Entrada && m_vista != Vista::Lista) {
    irPara(Vista::Hoje);
  }
  fecharDetalhe();
  m_compor.aberta = true;
  m_compor.data = data;
  m_focarCompor = true;
  sujar(true, true, false);
}

void NorvaldTarefasJanela::fecharComposicao() {
  m_entrada.setFocus(nullptr);
  m_compor = {};
  sujar(false, true, false);
}

tf::Frase NorvaldTarefasJanela::fraseAtual() const {
  static const std::vector<norvald::ListaDeTarefas> vazio;
  return tf::lerFrase(m_compor.texto, tf::hojeIso(), m_servico != nullptr ? m_servico->listas() : vazio);
}

void NorvaldTarefasJanela::salvarComposicao() {
  const tf::Frase f = fraseAtual();
  if (f.titulo.empty() || m_servico == nullptr) return;
  tf::Marcas marcas;
  marcas.prioridade = m_compor.prioridade != 0 ? m_compor.prioridade : (f.prioridade != 0 ? f.prioridade : 4);
  marcas.hora = f.hora;
  marcas.etiquetas = f.etiquetas;
  // o que foi clicado vale mais que o texto; sem nada, na visão Hoje a tarefa é de hoje
  std::string data = !m_compor.data.empty() ? m_compor.data : f.data;
  if (data == "-") data.clear();
  else if (data.empty() && m_vista == Vista::Hoje) data = tf::hojeIso();
  const std::string lista = !f.listaId.empty()          ? f.listaId
                            : !m_compor.listaId.empty() ? m_compor.listaId
                                                        : listaDaVista();
  const std::string nome = nomeDaLista(lista);
  m_servico->criar(lista, f.titulo, tf::escreverNotas({}, m_compor.descricao, marcas), data);
  m_compor = Composicao{.aberta = true};
  m_focarCompor = true;
  avisoCurto("Tarefa adicionada em " + nome);
  sujar(true, true, false);
}

void NorvaldTarefasJanela::reagendarAtrasadas() {
  if (m_servico == nullptr) return;
  const std::string hoje = tf::hojeIso();
  std::vector<std::pair<std::string, std::string>> alvos;
  std::vector<std::string> antes;
  for (const auto* t : tf::visaoHoje(m_servico->tarefas(), hoje).atrasadas) {
    alvos.emplace_back(t->listaId, t->id);
    antes.push_back(t->vence);
  }
  const auto mudar = [this](const std::string& lista, const std::string& id, const std::string& data) {
    tf::api::Edicao ed;
    ed.vence = data;
    m_servico->editar(lista, id, ed);
  };
  for (const auto& [lista, id] : alvos) mudar(lista, id, hoje);
  avisoCurto("Atrasadas reagendadas para hoje", [mudar, alvos, antes] {
    for (std::size_t i = 0; i < alvos.size(); ++i) mudar(alvos[i].first, alvos[i].second, antes[i]);
  });
}

void NorvaldTarefasJanela::selecionar(int passo) {
  if (m_ordem.empty()) return;
  const auto it = std::ranges::find(m_ordem, m_sel);
  int i = it == m_ordem.end() ? (passo > 0 ? 0 : static_cast<int>(m_ordem.size()) - 1)
                              : static_cast<int>(it - m_ordem.begin()) + passo;
  i = std::clamp(i, 0, static_cast<int>(m_ordem.size()) - 1);
  m_sel = m_ordem[static_cast<std::size_t>(i)];
  if (!m_detalheId.empty()) abrirDetalhe(m_sel);
  sujar(false, true, false);
}

void NorvaldTarefasJanela::reordenar(int passo) {
  // só onde a ordem é a da lista (a mesma do celular); nas outras ela vem da data e da prioridade
  if (m_vista != Vista::Entrada && m_vista != Vista::Lista) {
    avisoCurto("Para reordenar, abra a lista da tarefa");
    return;
  }
  if (const auto* t = tarefa(m_sel); t != nullptr && !t->feita) {
    m_servico->reordenar(t->listaId, t->id, passo);
  }
}
