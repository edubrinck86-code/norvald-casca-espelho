#pragma once

// Norvald OS (20/12/2026): data e hora do sistema pelo timedated (org.freedesktop.timedate1). Leitura com
// `timedatectl show` (sem senha); escrita com `busctl call --allow-interactive-authorization`, que passa pelo polkit
// (a janela de senha vem do agente polkit da casca). Tudo que decide (interpretar, filtrar, montar o comando) é estático
// e testado sem o sistema; só ler/listar/aplicar tocam em processo. Diagnóstico de 20/12: sem systemd-timesyncd (nem
// chrony) o timedated devolve CanNTP=no e o relógio nunca sincroniza; a página avisa em vez de mostrar uma chave morta.

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace norvald {

  struct EstadoDataHora {
    std::string fuso;
    bool ntpDisponivel = false; // CanNTP: existe um serviço de hora instalado
    bool ntpLigado = false;     // NTP: "acertar a hora sozinho"
    bool sincronizado = false;  // NTPSynchronized
    bool lido = false;          // false = timedatectl não respondeu
    bool operator==(const EstadoDataHora&) const = default;
  };

  class DataHora {
  public:
    static EstadoDataHora interpretarShow(std::string_view texto);
    static std::vector<std::string> interpretarFusos(std::string_view texto);
    // "sao paulo" acha America/Sao_Paulo; sem acento, sem maiúscula, "_" e "/" contam como espaço; todas as palavras têm
    // de aparecer. Busca vazia devolve vazio (a página só lista depois de digitar).
    static std::vector<std::string> filtrarFusos(const std::vector<std::string>& fusos, std::string_view busca, size_t limite);
    // "America/Sao_Paulo" → "Sao Paulo (America)"
    static std::string nomeDoFuso(std::string_view fuso);

    // formato do relógio da barra (std::format chrono) e a leitura de volta
    static std::string formatoRelogio(bool h24);
    static bool e24h(std::string_view formato);

    static std::vector<std::string> comandoFuso(const std::string& fuso);
    static std::vector<std::string> comandoNtp(bool ligar);

    // 24/12: leem no fundo e respondem no laço da tela. Eram síncronos e a página parava a tela uns 300 ms ao abrir.
    static void ler(std::function<void(EstadoDataHora)> pronto);
    static void listarFusos(std::function<void(std::vector<std::string>)> pronto);
    // a saída do comando, no laço da tela; vazia se ele falhou
    static void saidaDe(const std::vector<std::string>& comando, std::function<void(std::string)> pronto);
    // roda o comando no fundo; aoTerminar(ok, mensagem) volta na thread do processo, não na da tela
    static void aplicar(const std::vector<std::string>& comando, std::function<void(bool, std::string)> aoTerminar);
  };

} // namespace norvald
