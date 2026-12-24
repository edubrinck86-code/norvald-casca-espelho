#pragma once

// Norvald OS (20/12/2026): idioma e formato regional do sistema pelo localed (org.freedesktop.locale1). Idioma = LANG;
// formato regional = data, número, moeda, medidas e papel (LC_*). Se os dois são iguais, grava só LANG. O localed
// troca o conjunto inteiro de uma vez, então sempre montamos a lista toda. Só vale para quem entrar de novo (a sessão
// atual já carregou o ambiente). Só entram os locales que existem em `locale -a`: gravar um que não foi gerado deixa o
// sistema sem tradução.

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace norvald {

  struct OpcaoIdioma {
    std::string codigo; // pt_BR
    std::string nome;   // Português (Brasil)
    bool operator==(const OpcaoIdioma&) const = default;
  };

  struct EscolhaLocale {
    std::string idioma;   // pt_BR
    std::string regional; // pt_BR
    bool operator==(const EscolhaLocale&) const = default;
  };

  class IdiomaSistema {
  public:
    // as opções oferecidas, na ordem da tela
    static const std::vector<OpcaoIdioma>& opcoes();
    // das opções, as que o sistema tem (`locale -a` interpretado); o que não vier na lista some
    static std::vector<OpcaoIdioma> disponiveis(std::string_view saidaLocaleA);

    // lê "LANG=pt_BR.UTF-8 / LC_TIME=en_GB.UTF-8 ..." do `localectl status`; regional = LC_TIME, senão o idioma
    static EscolhaLocale interpretarStatus(std::string_view texto);
    static std::vector<std::string> montarLista(const EscolhaLocale& e);
    static std::vector<std::string> comando(const EscolhaLocale& e);

    // no fundo, com a resposta no laço da tela (24/12)
    static void ler(std::function<void(EscolhaLocale)> pronto);
    static void listar(std::function<void(std::vector<OpcaoIdioma>)> pronto);
    static void aplicar(const EscolhaLocale& e, std::function<void(bool, std::string)> aoTerminar);
  };

} // namespace norvald
