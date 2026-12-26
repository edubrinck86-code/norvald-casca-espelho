#pragma once

// Norvald OS (18/12/2026): de uma mudança pedida na tela Telas ao estado completo dos monitores. Mudar a escala ou a
// resolução de um monitor muda o tamanho lógico dele, então a posição de todos é recalculada para não abrir buraco nem
// sobrepor. Sem efeito colateral; quem aplica é o AplicadorTelas.

#include "shell/norvald/monitores.h"
#include "shell/norvald/perfis_kanshi.h"

#include <chrono>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace norvald::telas {

  struct Mudanca {
    std::string nome; // monitor que mudou ("" = só o lado)
    std::optional<double> escala;
    std::optional<std::pair<int, int>> resolucao;
    std::optional<double> hz;
    std::optional<Lado> lado; // onde ficam os externos em relação ao interno
    bool padrao = false;      // todos: resolução nativa, escala padrão e externos à direita
  };

  // Só os monitores ligados entram. O interno vai primeiro (sem interno, o primeiro da lista faz esse papel).
  // Resolução nova sem taxa nova: usa a maior taxa dela. Taxa que o monitor não tem naquela resolução: usa a maior.
  [[nodiscard]] std::vector<SaidaKanshi> planejar(const std::vector<Monitor>& atuais, const Mudanca& mudanca);

  // Os monitores ligados exatamente como estão (posição inclusive), para poder voltar a eles.
  [[nodiscard]] std::vector<SaidaKanshi> estadoAtual(const std::vector<Monitor>& atuais);

  // true se algum monitor tem escala, resolução ou taxa fora do padrão, ou o externo não está à direita
  [[nodiscard]] bool foraDoPadrao(const std::vector<Monitor>& atuais);

  // mudança de escala, resolução ou taxa pode deixar a tela inutilizável; só de posição não pede confirmação
  [[nodiscard]] bool pedeConfirmacao(const std::vector<SaidaKanshi>& antes, const std::vector<SaidaKanshi>& depois);

  // Prazo para a pessoa dizer "manter". O relógio vem de fora para o teste não esperar 15 s.
  class PrazoConfirmacao {
  public:
    using Instante = std::chrono::steady_clock::time_point;
    static constexpr std::chrono::seconds kPrazo{15};

    void iniciar(Instante agora);
    void encerrar();
    [[nodiscard]] bool pendente() const;
    // segundos que faltam, arredondados para cima (15 logo ao começar); 0 sem pendência
    [[nodiscard]] int segundos(Instante agora) const;
    // hora de voltar ao anterior: acabou o prazo ou a janela em que se responderia fechou
    [[nodiscard]] bool venceu(Instante agora, bool janelaAberta) const;

  private:
    std::optional<Instante> m_fim;
  };

  // Os perfis que o kanshi deve ter depois da mudança: o conjunto inteiro e, havendo externo, o do interno sozinho
  // (com a mesma escala), para a escala não voltar quando o monitor sai.
  [[nodiscard]] std::vector<PerfilKanshi> perfisDoPlano(const std::vector<SaidaKanshi>& plano, bool temInterno);

  // "norvald_eDP-1_HDMI-A-2"; só letras, números, "-" e "_"
  [[nodiscard]] std::string nomeDoPerfil(const std::vector<SaidaKanshi>& saidas);

} // namespace norvald::telas
