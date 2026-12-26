#include "shell/norvald/arquivos_desfazer.h"

#include "shell/norvald/arquivos_recortar.h"
#include "shell/norvald/arquivos_renomear.h"

#include <algorithm>
#include <utility>

namespace norvald {

  void ArquivosDesfazer::registrar(std::vector<Passo> passos) {
    if (passos.empty()) return;
    m_acoes.push_back(std::move(passos));
    if (m_acoes.size() > kTeto) m_acoes.erase(m_acoes.begin());
  }

  ArquivosDesfazer::Resultado ArquivosDesfazer::desfazer(const ArquivosLixeira& lixeira) {
    Resultado r;
    if (m_acoes.empty()) return r;
    r.havia = true;
    const auto passos = std::move(m_acoes.back());
    m_acoes.pop_back();
    const bool temLixo = std::ranges::any_of(passos, [](const Passo& p) { return p.tipo == Passo::Tipo::Lixeira; });
    const auto naLixeira = temLixo ? lixeira.listar() : std::vector<ArquivosLixeira::Entrada>{};

    for (auto it = passos.rbegin(); it != passos.rend(); ++it) {
      const Passo& p = *it;
      if (p.tipo == Passo::Tipo::Lixeira) {
        // o nome dentro da lixeira pode ter sido reaproveitado depois de esvaziar: confere de onde veio
        const bool mesmo = std::ranges::any_of(naLixeira, [&](const ArquivosLixeira::Entrada& e) {
          return e.nome == p.noLixo && e.origem == p.antes;
        });
        const auto volta = mesmo ? lixeira.restaurar(p.noLixo)
                                 : ArquivosLixeira::Resultado{false, "não está mais na lixeira", {}};
        if (volta.ok) {
          r.voltaram.emplace_back(volta.nome);
        } else {
          r.erro = p.antes.filename().string() + ": " + volta.erro;
        }
        continue;
      }
      std::string erro;
      if (p.tipo == Passo::Tipo::Renomear) {
        const auto volta = ArquivosRenomear::aplicar(p.agora, p.antes.filename().string());
        if (!volta.ok) erro = volta.erro;
      } else {
        const auto volta = ArquivosRecortar::moverParaPasta(p.agora, p.antes.parent_path());
        if (!volta.ok) erro = volta.erro;
      }
      if (erro.empty()) {
        r.voltaram.push_back(p.antes);
      } else {
        r.erro = p.agora.filename().string() + ": " + erro;
      }
    }
    return r;
  }

} // namespace norvald
