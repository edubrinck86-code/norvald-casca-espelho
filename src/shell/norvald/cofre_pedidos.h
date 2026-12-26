#pragma once

// Norvald OS (22/12/2026): um app quer usar uma chave e a regra é "pedir". O serviço segura o app; daqui sai o aviso
// com Permitir uma vez, Sempre e Negar. Espera a novidade parado na conexão, sem ficar perguntando.

#include "core/timer_manager.h"
#include "shell/norvald/cofre_cliente.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>

class NotificationManager;

namespace norvald {

  class CofrePedidos {
  public:
    CofrePedidos(NotificationManager& avisos, std::function<void()> abrirCofre)
        : m_avisos(avisos), m_abrirCofre(std::move(abrirCofre)) {}
    ~CofrePedidos() { *m_vivo = false; }
    CofrePedidos(const CofrePedidos&) = delete;
    CofrePedidos& operator=(const CofrePedidos&) = delete;

    void comecar() { esperar(); }

  private:
    void esperar();
    void chegou(const CofreResposta& r);
    void mostrar(const CofrePedido& p, const std::string& par);
    void decidir(const CofrePedido& p, const std::string& decisao);
    void avisar(const std::string& titulo, const std::string& texto);

    NotificationManager& m_avisos;
    std::function<void()> m_abrirCofre;
    CofreCliente m_cliente;
    std::uint64_t m_versao = 0;
    std::map<std::string, std::uint32_t> m_abertos; // app|chave → aviso na tela
    std::uint32_t m_avisoFechado = 0;
    int m_semResposta = 0;
    Timer m_denovo;
    std::shared_ptr<bool> m_vivo = std::make_shared<bool>(true);
  };

} // namespace norvald
