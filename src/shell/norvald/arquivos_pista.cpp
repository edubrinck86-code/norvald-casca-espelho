#include "shell/norvald/arquivos_pista.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace norvald {

  void ArquivosPista::setReceita(Receita receita) {
    m_receita = std::move(receita);
    m_conferir = true;
    markLayoutDirty();
  }

  ArquivosGrade ArquivosPista::gradePara(float largura) const {
    return {m_receita.total, largura, m_receita.itemLargura, m_receita.itemAltura, m_receita.vao};
  }

  // as fichas são medidas uma vez, em organizar(); o layout da janela passa por aqui várias vezes por quadro
  void ArquivosPista::doLayout(Renderer& /*renderer*/) {}

  LayoutSize ArquivosPista::doMeasure(Renderer& /*renderer*/, const LayoutConstraints& constraints) {
    const float largura = constraints.hasMaxWidth ? constraints.maxWidth : width();
    return constraints.constrain(LayoutSize{.width = largura, .height = gradePara(largura).alturaTotal()});
  }

  void ArquivosPista::doArrange(Renderer& /*renderer*/, const LayoutRect& rect) {
    setPosition(rect.x, rect.y);
    setSize(rect.width, gradePara(rect.width).alturaTotal());
  }

  void ArquivosPista::dispor(Renderer& renderer, int indice, Node& no) const {
    const auto q = m_grade.item(indice);
    no.arrange(renderer, LayoutRect{.x = q.x, .y = q.y, .width = q.largura, .height = q.altura});
  }

  void ArquivosPista::montar(Renderer& renderer, int indice) {
    if (m_fichas.contains(indice)) return;
    auto no = m_receita.criar(indice);
    if (no == nullptr) return;
    // na ordem dos itens, para o Tab andar na ordem da tela
    const auto lugar = static_cast<std::size_t>(std::distance(m_fichas.begin(), m_fichas.lower_bound(indice)));
    Node* cru = insertChildAt(lugar, std::move(no));
    m_fichas.emplace(indice, Ficha{.no = cru, .chave = m_receita.chave(indice)});
    dispor(renderer, indice, *cru);
  }

  void ArquivosPista::esquecer(int indice) {
    const auto it = m_fichas.find(indice);
    if (it == m_fichas.end()) return;
    (void)removeChild(it->second.no);
    m_fichas.erase(it);
  }

  bool ArquivosPista::precisaOrganizar(float topo, float base) const {
    const float meia = (base - topo) * kFolgaTelas * 0.5F;
    const auto f = m_grade.entre(topo - meia, base + meia);
    return f.inicio < f.fim && (!m_fichas.contains(f.inicio) || !m_fichas.contains(f.fim - 1));
  }

  bool ArquivosPista::organizar(Renderer& renderer, float topo, float base, std::chrono::microseconds paraFolga) {
    if (!m_receita.criar) return false;
    const auto inicio = std::chrono::steady_clock::now();
    if (std::exchange(m_conferir, false)) {
      for (auto it = m_fichas.begin(); it != m_fichas.end();) {
        if (it->first < m_receita.total && it->second.chave == m_receita.chave(it->first)) {
          ++it;
          continue;
        }
        (void)removeChild(it->second.no);
        it = m_fichas.erase(it);
      }
    }
    const ArquivosGrade nova = gradePara(width());
    const bool mudou = nova != m_grade;
    m_grade = nova;

    // o que ficou longe sai, uma tela depois da folga para não ficar montando e desmontando
    const float tela = std::max(1.0F, base - topo);
    const auto guarda = m_grade.entre(topo - tela * (kFolgaTelas + 1.0F), base + tela * (kFolgaTelas + 1.0F));
    for (auto it = m_fichas.begin(); it != m_fichas.end();) {
      if (it->first >= guarda.inicio && it->first < guarda.fim) {
        if (mudou || it->second.no->layoutDirty()) dispor(renderer, it->first, *it->second.no);
        ++it;
        continue;
      }
      (void)removeChild(it->second.no);
      it = m_fichas.erase(it);
    }

    const auto vista = m_grade.entre(topo, base);
    for (int i = vista.inicio; i < vista.fim; ++i) montar(renderer, i);

    // a folga: do mais perto para o mais longe, até acabar o tempo deste quadro
    const auto folga = m_grade.entre(topo - tela * kFolgaTelas, base + tela * kFolgaTelas);
    int antes = vista.inicio - 1;
    int depois = vista.fim;
    while (antes >= folga.inicio || depois < folga.fim) {
      const bool faltaDepois = depois < folga.fim && !m_fichas.contains(depois);
      const bool faltaAntes = antes >= folga.inicio && !m_fichas.contains(antes);
      if ((faltaDepois || faltaAntes) && std::chrono::steady_clock::now() - inicio >= paraFolga) return true;
      if (faltaDepois) montar(renderer, depois);
      if (faltaAntes) montar(renderer, antes);
      if (depois < folga.fim) ++depois;
      if (antes >= folga.inicio) --antes;
    }
    return false;
  }

} // namespace norvald
