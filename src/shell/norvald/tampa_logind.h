#pragma once

// Norvald OS (18/12/2026): o que o notebook faz quando a tampa fecha. Quem decide é o logind (não o Wayfire), e ele já
// separa os dois casos que a Central mostra: sem monitor (HandleLidSwitch) e com monitor ou dock ligado
// (HandleLidSwitchDocked). Gravamos um drop-in em /etc/systemd/logind.conf.d com pkexec. A página Energia mexe em
// "aoFechar"; a página Telas mexe em "comMonitor". Os dois usam esta classe e sempre regravam o arquivo inteiro.

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace norvald {

  enum class AcaoTampa { Suspender, Ignorar };

  struct ConfigTampa {
    AcaoTampa aoFechar = AcaoTampa::Suspender;  // sem monitor externo
    AcaoTampa comMonitor = AcaoTampa::Ignorar;  // com monitor externo: Ignorar = continua usando com a tampa fechada
    bool operator==(const ConfigTampa&) const = default;
  };

  class TampaLogind {
  public:
    static constexpr const char* kArquivoPadrao = "/etc/systemd/logind.conf.d/50-norvald-tampa.conf";

    explicit TampaLogind(std::string arquivo = kArquivoPadrao);

    // sem o arquivo vale o padrão do próprio logind (suspende; com monitor ignora), que é o que está valendo de fato
    ConfigTampa ler() const;
    static ConfigTampa interpretar(std::string_view texto);
    static std::string gerar(const ConfigTampa& cfg);

    // escreve a versão nova num arquivo temporário (em tmpDir) e devolve o comando pkexec que a instala e manda o
    // logind reler; vazio se não deu para escrever. Quem chama roda o comando de forma assíncrona.
    std::vector<std::string> prepararAplicacao(const ConfigTampa& cfg, const std::string& tmpDir) const;

  private:
    std::string m_arquivo;
  };

} // namespace norvald
