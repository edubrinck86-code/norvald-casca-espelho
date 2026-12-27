#pragma once

// Norvald OS: de onde a Agenda lê e onde escreve. Há duas: a do Google (FonteGoogle) e a de demonstração, em
// memória e sem rede (FonteDemo). A tela só conhece esta.

#include "shell/norvald/agenda_tipos.h"

#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace norvald::agenda {

  class Fonte {
  public:
    enum class Estado { Pronto, Carregando, SemConta, SemInternet };

    Fonte() = default;
    virtual ~Fonte() = default;
    Fonte(const Fonte&) = delete;
    Fonte& operator=(const Fonte&) = delete;

    [[nodiscard]] virtual Estado estado() const = 0;
    [[nodiscard]] virtual std::vector<Agenda> agendas() const = 0;
    [[nodiscard]] virtual std::vector<Evento> eventos() const = 0;
    // aoCriar recebe o id definitivo do evento novo
    using Criado = std::function<void(const std::string& id)>;
    virtual void criar(const Rascunho& r, Criado aoCriar) = 0;
    virtual void alterar(const Evento& antes, const Rascunho& depois, Alcance alcance) = 0;
    virtual void apagar(const Evento& e, Alcance alcance) = 0;
    virtual void atualizar() = 0;

    void aoMudar(std::function<void()> cb) { m_aoMudar = std::move(cb); }
    // a última escrita que falhou, em uma linha; vazio = nada
    [[nodiscard]] const std::string& erro() const noexcept { return m_erro; }
    void esquecerErro() { m_erro.clear(); }

  protected:
    void avisar() {
      if (m_aoMudar) {
        m_aoMudar();
      }
    }
    std::string m_erro;

  private:
    std::function<void()> m_aoMudar;
  };

} // namespace norvald::agenda
