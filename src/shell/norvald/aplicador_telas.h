#pragma once

// Norvald OS (18/12/2026): põe o plano das telas para valer. Duas coisas, nesta ordem: o wlr-randr muda os monitores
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

    // false se o wlr-randr recusou; o arquivo do kanshi só é gravado depois que o compositor aceitou
    bool aplicar(const std::vector<Monitor>& atuais, const Mudanca& mudanca) const;

  private:
    bool gravarKanshi(const std::vector<PerfilKanshi>& perfis) const;
    void recarregarKanshi() const;

    std::string m_arquivo;
  };

} // namespace norvald::telas
