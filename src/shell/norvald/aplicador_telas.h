#pragma once

// Norvald OS (18/12/2026): põe o plano das telas para valer. São dois passos separados: o wlr-randr muda os monitores
// agora (o Wayfire fala wlr-output-management); o arquivo do kanshi guarda o mesmo para quando um monitor entrar ou sair.
// Só efeito colateral; a decisão do que gravar está em plano_telas.

#include "shell/norvald/monitores.h"
#include "shell/norvald/plano_telas.h"

#include <string>
#include <vector>

namespace norvald::telas {

  class AplicadorTelas {
  public:
    // arquivo do kanshi; vazio = ~/.config/kanshi/config
    explicit AplicadorTelas(std::string arquivoKanshi = {});

    // monitores de agora, pelo wlr-randr; vazio se o comando não existe ou falhou
    [[nodiscard]] std::vector<Monitor> ler() const;

    // muda os monitores agora, sem gravar; false se o wlr-randr recusou
    bool mostrar(const std::vector<SaidaKanshi>& saidas) const;
    // grava no kanshi o que já está valendo
    void guardar(const std::vector<SaidaKanshi>& plano, bool temInterno) const;
    // desfaz uma mudança não confirmada; se o conjunto de monitores mudou, o perfil gravado do kanshi decide
    void voltar(const std::vector<SaidaKanshi>& antes) const;

    // espelhar usa o script do sistema, que precisa do wl-mirror; sem os dois o controle não aparece
    [[nodiscard]] bool espelhoDisponivel() const;
    [[nodiscard]] bool espelhando() const;
    void espelhar(bool ligar) const;

  private:
    bool gravarKanshi(const std::vector<PerfilKanshi>& perfis) const;
    void recarregarKanshi() const;

    std::string m_arquivo;
  };

} // namespace norvald::telas
