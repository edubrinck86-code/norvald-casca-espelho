#pragma once

// Norvald OS (18/12/2026): "Limpar cache" da tela Armazenamento. Apaga o CONTEÚDO da pasta de cache da conta, nunca
// a pasta. Só cache: Downloads e Documentos são do usuário e não passam por aqui (decisão do arquivo botão-a-botão).

#include <cstdint>
#include <string>
#include <vector>

namespace norvald {

  class ArmazenamentoLimpeza {
  public:
    // 18/12/2026 (revisão do Opus): lista do que PODE sair, não do que fica. No ~/.cache moram coisas que não são
    // lixo (Codex, runtimes, o Claude), que ele quis manter na limpeza de hoje; o que não está aqui nunca é apagado.
    [[nodiscard]] static std::vector<std::string> apagaveisPadrao();

    // true só se `pasta` é um caminho absoluto de pelo menos 3 níveis (/home/x/.cache) e não a raiz do HOME;
    // trava contra um XDG_CACHE_HOME mal posto apagar o HOME ou o sistema
    [[nodiscard]] static bool pastaSegura(const std::string& pasta, const std::string& home);

    // apaga os itens de primeiro nível de `pasta` cujo nome está em `apagaveis` (nome exato, ou prefixo quando
    // termina em '*'). Link simbólico sai como link
    // (o alvo fica). Devolve os bytes liberados; 0 se a pasta não é segura. Fora da thread da tela.
    // 20/12/2026: quanto `limpar` liberaria, medido pela MESMA seleção. O aviso de confirmação mostrava o tamanho do
    // ~/.cache inteiro (2,7 GB) e a limpeza apagava só a lista (0,9 GB); agora os dois números são este.
    [[nodiscard]] static std::uint64_t medirApagavel(const std::string& pasta, const std::string& home,
                                                     const std::vector<std::string>& apagaveis = apagaveisPadrao());

    static std::uint64_t limpar(const std::string& pasta, const std::string& home,
                                const std::vector<std::string>& apagaveis = apagaveisPadrao());
  };

} // namespace norvald
