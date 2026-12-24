#pragma once

// Norvald OS (14/12/2026): o nome de cada espaço de trabalho vem da pasta em que se trabalha, não de uma lista
// fixa (ele: "o workspace tem que se autonomear pro que está sendo trabalhado"). Ao abrir um espaço novo, a
// pessoa escolhe a pasta e o espaço toma o nome dela. Guardado por área do labwc ("1".."4") em
// ~/.local/state/noctalia/espacos.json, para sobreviver a reinícios da casca.

#include <optional>
#include <string>
#include <unordered_map>

namespace norvald {

  struct PastaDoEspaco {
    std::string nome;  // o que aparece na pílula ("Tese")
    std::string pasta; // a raiz do trabalho no disco
  };

  class EspacosNomes {
  public:
    static EspacosNomes& instancia();

    std::optional<PastaDoEspaco> de(const std::string& area) const;
    void dar(const std::string& area, PastaDoEspaco p);
    void soltar(const std::string& area);

  private:
    EspacosNomes();
    void ler();
    void gravar() const;

    std::unordered_map<std::string, PastaDoEspaco> m_areas;
  };

} // namespace norvald
