#pragma once

// 22/12/2026: o seletor de arquivos do sistema. Todo app que pede "abrir" ou "salvar" pelo portal (GTK4, Chrome,
// Electron, Flatpak) chega aqui, e a janela do Arquivos atende no lugar da do xdg-desktop-portal-gtk.
// Registrado em norvald.portal (na imagem do sistema); quem escolhe é o portals.conf (FileChooser=norvald).

#include "shell/norvald/arquivos_escolha.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <sdbus-c++/sdbus-c++.h>
#include <string>
#include <vector>

class SessionBus;

class SeletorPortal {
public:
  using Resultados = std::map<std::string, sdbus::Variant>;
  using Regra = sdbus::Struct<std::uint32_t, std::string>;                 // (0 glob | 1 mime, padrão)
  using Filtro = sdbus::Struct<std::string, std::vector<Regra>>;           // (nome, regras)
  using Opcao = sdbus::Struct<std::string, std::string>;
  using Escolha = sdbus::Struct<std::string, std::string, std::vector<Opcao>, std::string>;

  using Abrir = std::function<void(std::uint64_t id, norvald::PedidoEscolha pedido)>;
  using Fechar = std::function<void(std::uint64_t id)>;

  // lança se o nome no barramento já tem dono
  SeletorPortal(SessionBus& bus, Abrir abrir, Fechar fechar);
  ~SeletorPortal();
  SeletorPortal(const SeletorPortal&) = delete;
  SeletorPortal& operator=(const SeletorPortal&) = delete;

  void responder(std::uint64_t id, const norvald::RespostaEscolha& resposta);

  // o que o app pediu, na língua da janela (separado para ser testado sem barramento)
  [[nodiscard]] static norvald::PedidoEscolha
  traduzir(norvald::PedidoEscolha::Tipo tipo, const std::string& mae, const std::string& titulo,
           const Resultados& opcoes);

private:
  struct Aberto {
    std::unique_ptr<sdbus::IObject> pedido; // o objeto Request: o app pode desistir por ele
    sdbus::Result<std::uint32_t, Resultados> resultado;
    std::vector<Filtro> filtros;
    std::vector<Opcao> escolhas;
  };
  void atender(sdbus::Result<std::uint32_t, Resultados>&& resultado, norvald::PedidoEscolha::Tipo tipo,
               const sdbus::ObjectPath& alca, const std::string& mae, const std::string& titulo,
               const Resultados& opcoes);

  SessionBus& m_bus;
  Abrir m_abrir;
  Fechar m_fechar;
  std::uint64_t m_proximo = 1;
  std::map<std::uint64_t, Aberto> m_abertos;
  std::unique_ptr<sdbus::IObject> m_objeto;
};
