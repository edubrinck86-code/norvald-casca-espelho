#pragma once

// Norvald OS (18/12/2026): os atalhos do sistema que a tela Atalhos mostra, lidos do wayfire.ini.
// 20/12/2026: a tela mostra o atalho do TECLADO MAC (`mac`: Cmd+Q, Ctrl+Cmd+←...), que o keyd traduz na combinação
// do Wayfire (`padrao`). `ativo` diz se o wayfire.ini tem de fato a combinação esperada. Todos são só leitura
// (decisão de 18/12: sem edição); `trocar` fica para quando houver motivo. Quem grava é a WayfireIni.

#include "core/input/key_chord.h"
#include "shell/norvald/wayfire_ini.h"

#include <string>
#include <string_view>
#include <vector>

namespace norvald {

  struct Atalho {
    const char* id;
    const char* nome;
    const char* grupo;        // "Janelas", "Espaços", "Sistema"
    const char* secao;        // seção do wayfire.ini
    const char* chave;        // opção do atalho (em [command]: binding_xxx)
    const char* comandoChave; // só em [command]: command_xxx; "" nos plugins
    const char* comando;      // valor de command_xxx quando for preciso criar
    const char* padrao;       // o do Norvald, no texto do Wayfire ("" = sem atalho no Wayfire)
    const char* mac;          // o que a pessoa tecla no Mac, para mostrar ("" = sem atalho)
    bool editavel;
  };

  struct AtalhoLinha {
    const Atalho* def = nullptr;
    std::string combo; // o que está no wayfire.ini (canônico, primeira alternativa de teclado); "" = nada
    // o wayfire.ini tem a combinação que o keyd emite para este atalho (ou o atalho não depende do Wayfire)
    bool ativo = true;
  };

  struct ResultadoTroca {
    bool ok = false;
    std::string aviso; // pt-BR, pronto para mostrar
  };

  class AtalhosCatalogo {
  public:
    explicit AtalhosCatalogo(WayfireIni& ini) : m_ini(ini) {}

    static const std::vector<Atalho>& todos();

    // minúsculas sem acento, para a busca achar "espaco" em "Espaço"
    static std::string dobrar(std::string_view s);

    std::vector<AtalhoLinha> linhas() const;

    // busca por nome, grupo ou pelo atalho escrito ("cmd+q", "ctrl"); termo vazio devolve tudo
    static std::vector<AtalhoLinha> filtrar(const std::vector<AtalhoLinha>& linhas, std::string_view termo);

    // Recusa: atalho que não é editável, sem modificador, tecla fora da tabela, ou já usado por outro.
    ResultadoTroca trocar(std::string_view id, const KeyChord& acorde);

    // Preenche só o que falta no arquivo (nunca sobrescreve) e garante o plugin oswitch para mover entre telas.
    // Devolve quantas chaves escreveu. Quem chama é a casca ao subir no Wayfire (INTEGRACAO-F1.md), não a tela.
    // Chave que existe com outro valor fica como está: o bloco wayfire-atalhos-20-12.ini é quem corrige.
    int garantirPadroes();

    // Texto de tela do atalho do Mac ("Sem atalho" quando vazio).
    static std::string rotuloMac(const Atalho& a);

  private:
    std::string comboAtual(const Atalho& a) const;

    WayfireIni& m_ini;
  };

} // namespace norvald
