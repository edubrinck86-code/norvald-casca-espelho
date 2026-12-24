#pragma once

// Norvald OS (14/12/2026): avisos do motor no topo, agrupados por trabalho. Escuta /eventos da porta do motor
// (127.0.0.1:8794). Era o serviço eventos.luau do plugin (13/12); virou nativo pela regra de nada visível em plugin.
// Agrupar importa: o 1º ciclo de um trabalho grande são centenas de documentos (o Exemplo teve 140).

#include "core/timer_manager.h"
#include "net/http_client.h"

#include <chrono>
#include <cstdint>
#include <map>
#include <optional>
#include <memory>
#include <string>

namespace norvald {

  class MotorEventos {
  public:
    explicit MotorEventos(HttpClient& http);
    ~MotorEventos();

    MotorEventos(const MotorEventos&) = delete;
    MotorEventos& operator=(const MotorEventos&) = delete;

    void iniciar();
    // depois de acordar da suspensão o fluxo velho está morto: reconecta já
    void religar();

  private:
    struct Pendente {
      int entrou = 0;
      int mudou = 0;
      std::string primeiro;
    };
    struct Caido {
      int n = 0;
      std::string primeiro;
    };

    void ligar();
    void agendarReligar();
    void receber(std::string_view pedaco);
    void evento(std::string_view json);
    void despejar();
    // um aviso vivo por trabalho, trocado no lugar; o mesmo texto não volta em menos de 10 min
    void avisar(const std::string& trabalho, const std::string& texto);

    HttpClient& m_http;
    std::optional<HttpClient::StreamId> m_fluxo;
    std::string m_buffer;
    std::chrono::milliseconds m_pausa{2000};
    Timer m_religar;
    Timer m_janela;
    std::map<std::string, Pendente> m_pendentes;
    std::map<std::string, Caido> m_caidos;
    struct Ultimo {
      std::uint32_t id = 0;
      std::string texto;
      std::chrono::steady_clock::time_point quando{};
    };
    std::map<std::string, Ultimo> m_ultimos; // por trabalho
    std::shared_ptr<bool> m_vivo = std::make_shared<bool>(true);
  };

} // namespace norvald
