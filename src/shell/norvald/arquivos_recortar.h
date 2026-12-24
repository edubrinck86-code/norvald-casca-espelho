#pragma once

// Norvald OS v4 (21/12/2026): Cmd+C / Cmd+X / Cmd+V do Arquivos com a prateleira. Copiar e recortar põem o arquivo
// na prateleira (recortado fica tracejado lá); colar na pasta aberta MOVE o que está recortado e tira da prateleira.
// A prateleira e o mover entram por funções (a janela liga a prateleira_transito.h), para o fluxo ser testado
// sem tela e sem tocar no disco.

#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace norvald {

  class ArquivosRecortar {
  public:
    struct Resultado {
      bool ok = false;
      std::string erro;
    };

    struct Dependencias {
      std::function<void(const std::string&, bool)> guardar;       // prateleira::guardar(caminho, recortado)
      std::function<std::vector<std::string>()> recortados;        // prateleira::recortados()
      std::function<void()> soltar;                                // prateleira::soltarRecortados()
      std::function<bool(const std::filesystem::path&)> existe;    // o arquivo ainda está lá?
      std::function<Resultado(const std::filesystem::path&, const std::filesystem::path&)> mover; // (origem, pastaDestino)
    };

    struct Colagem {
      int movidos = 0;
      int jaAqui = 0;       // já estavam nesta pasta: nada a fazer
      int sumiram = 0;      // não existem mais: ignorados
      std::vector<std::string> erros; // "nome: motivo"
      std::string aviso;    // frase pronta para o rodapé; vazia se não havia o que colar
    };

    // Cmd+C (recortado=false) e Cmd+X (recortado=true)
    static void guardar(const std::filesystem::path& arquivo, bool recortado, const Dependencias& dep);
    // Cmd+V: sem recortados não faz nada. Só chama soltar() se nenhum falhou: o que falhou continua recortado
    // para a pessoa tentar de novo em outra pasta.
    [[nodiscard]] static Colagem colar(const std::filesystem::path& pastaAtual, const Dependencias& dep);
    [[nodiscard]] static bool haRecortados(const Dependencias& dep);

    // mover de verdade: nunca sobrescreve (renameat2 NOREPLACE); entre discos copia e só então apaga a origem;
    // recusa mover uma pasta para dentro dela mesma
    [[nodiscard]] static Resultado moverParaPasta(const std::filesystem::path& origem,
                                                  const std::filesystem::path& pastaDestino);
  };

} // namespace norvald
