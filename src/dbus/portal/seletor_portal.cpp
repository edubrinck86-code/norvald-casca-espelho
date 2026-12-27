#include "dbus/portal/seletor_portal.h"

#include "core/deferred_call.h"
#include "core/log.h"
#include "dbus/session_bus.h"

#include <algorithm>
#include <filesystem>
#include <utility>

namespace {

  constexpr Logger kLog("seletor");

  const sdbus::ServiceName kNome{"org.freedesktop.impl.portal.desktop.norvald"};
  const sdbus::ObjectPath kCaminho{"/org/freedesktop/portal/desktop"};
  constexpr auto kInterface = "org.freedesktop.impl.portal.FileChooser";
  constexpr auto kInterfacePedido = "org.freedesktop.impl.portal.Request";
  // respostas do portal: 0 escolheu, 1 a pessoa cancelou, 2 terminou de outro jeito
  constexpr std::uint32_t kEscolheu = 0;
  constexpr std::uint32_t kCancelou = 1;

  template <typename T> T opcao(const SeletorPortal::Resultados& o, const char* chave, T padrao) {
    const auto it = o.find(chave);
    return it != o.end() && it->second.containsValueOfType<T>() ? it->second.get<T>() : padrao;
  }

  // caminhos vêm como bytes terminados em zero (nome de arquivo não é obrigado a ser UTF-8)
  std::string bytes(const std::vector<std::uint8_t>& b) {
    std::string s(b.begin(), b.end());
    s.resize(std::min(s.size(), s.find('\0')));
    return s;
  }

} // namespace

SeletorPortal::SeletorPortal(SessionBus& bus, Abrir abrir, Fechar fechar)
    : m_bus(bus), m_abrir(std::move(abrir)), m_fechar(std::move(fechar)) {
  m_objeto = sdbus::createObject(m_bus.connection(), kCaminho);
  const auto metodo = [this](const char* nome, norvald::PedidoEscolha::Tipo tipo) {
    return sdbus::registerMethod(nome)
        .withInputParamNames("handle", "app_id", "parent_window", "title", "options")
        .withOutputParamNames("response", "results")
        .implementedAs([this, tipo](
                           sdbus::Result<std::uint32_t, Resultados>&& resultado, sdbus::ObjectPath alca,
                           std::string /*app*/, std::string mae, std::string titulo, Resultados opcoes
                       ) { atender(std::move(resultado), tipo, alca, mae, titulo, opcoes); });
  };
  using Tipo = norvald::PedidoEscolha::Tipo;
  m_objeto
      ->addVTable(
          metodo("OpenFile", Tipo::Abrir), metodo("SaveFile", Tipo::Salvar), metodo("SaveFiles", Tipo::SalvarVarios)
      )
      .forInterface(kInterface);
  m_bus.connection().requestName(kNome);
  kLog.info("seletor de arquivos do sistema ativo");
}

SeletorPortal::~SeletorPortal() {
  try {
    m_bus.connection().releaseName(kNome);
  } catch (const std::exception& e) {
    kLog.debug("ao soltar o nome: {}", e.what());
  }
}

norvald::PedidoEscolha SeletorPortal::traduzir(
    norvald::PedidoEscolha::Tipo tipo, const std::string& mae, const std::string& titulo, const Resultados& opcoes
) {
  norvald::PedidoEscolha p;
  p.tipo = tipo;
  if (tipo == norvald::PedidoEscolha::Tipo::Abrir && opcao(opcoes, "directory", false)) {
    p.tipo = norvald::PedidoEscolha::Tipo::Pasta;
  }
  p.varios = tipo == norvald::PedidoEscolha::Tipo::Abrir && opcao(opcoes, "multiple", false);
  p.titulo = titulo;
  p.janelaMae = mae;
  p.botao = opcao(opcoes, "accept_label", std::string());
  p.nome = opcao(opcoes, "current_name", std::string());
  p.pasta = bytes(opcao(opcoes, "current_folder", std::vector<std::uint8_t>{}));
  if (const std::filesystem::path atual = bytes(opcao(opcoes, "current_file", std::vector<std::uint8_t>{}));
      !atual.empty()) {
    if (p.pasta.empty()) p.pasta = atual.parent_path();
    if (p.nome.empty()) p.nome = atual.filename().string();
  }
  p.nome = std::filesystem::path(p.nome).filename().string(); // o app sugere nome, nunca caminho
  for (const auto& f : opcao(opcoes, "files", std::vector<std::vector<std::uint8_t>>{})) {
    if (auto nome = std::filesystem::path(bytes(f)).filename().string(); !nome.empty()) p.nomes.push_back(nome);
  }
  const auto filtros = opcao(opcoes, "filters", std::vector<Filtro>{});
  const auto atual = opcao(opcoes, "current_filter", Filtro{});
  for (const auto& f : filtros) {
    norvald::FiltroEscolha novo{.nome = f.get<0>()};
    for (const auto& r : f.get<1>()) (r.get<0>() == 0 ? novo.globs : novo.mimes).push_back(r.get<1>());
    if (p.filtro < 0 && f == atual) p.filtro = static_cast<int>(p.filtros.size());
    p.filtros.push_back(std::move(novo));
  }
  if (p.filtro < 0 && !p.filtros.empty()) p.filtro = 0;
  return p;
}

void SeletorPortal::atender(
    sdbus::Result<std::uint32_t, Resultados>&& resultado, norvald::PedidoEscolha::Tipo tipo,
    const sdbus::ObjectPath& alca, const std::string& mae, const std::string& titulo, const Resultados& opcoes
) {
  const std::uint64_t id = m_proximo++;
  Aberto a;
  a.resultado = std::move(resultado);
  a.filtros = opcao(opcoes, "filters", std::vector<Filtro>{});
  // caixinhas extras do app ("abrir só para leitura"): a janela não as mostra, então volta o valor inicial de cada uma
  for (const auto& e : opcao(opcoes, "choices", std::vector<Escolha>{})) {
    const auto& lista = e.get<2>();
    std::string valor = e.get<3>();
    if (valor.empty()) valor = lista.empty() ? "false" : lista.front().get<0>();
    a.escolhas.emplace_back(e.get<0>(), valor);
  }
  try {
    a.pedido = sdbus::createObject(m_bus.connection(), alca);
    a.pedido
        ->addVTable(sdbus::registerMethod("Close").implementedAs([this, id] {
          // o objeto deste método morre junto com o pedido: só depois de ele voltar
          DeferredCall::callLater([this, id] {
            m_fechar(id);
            responder(id, {});
          });
        }))
        .forInterface(kInterfacePedido);
  } catch (const std::exception& e) {
    kLog.warn("pedido sem objeto de cancelamento: {}", e.what());
  }
  m_abertos.emplace(id, std::move(a));
  m_abrir(id, traduzir(tipo, mae, titulo, opcoes));
}

void SeletorPortal::responder(std::uint64_t id, const norvald::RespostaEscolha& resposta) {
  auto no = m_abertos.extract(id);
  if (no.empty()) return;
  Aberto& a = no.mapped();
  Resultados r;
  if (resposta.ok) {
    std::vector<std::string> uris;
    for (const auto& c : resposta.caminhos) uris.push_back(norvald::uriDoArquivo(c));
    r.emplace("uris", sdbus::Variant(uris));
    r.emplace("writable", sdbus::Variant(true));
    r.emplace("choices", sdbus::Variant(a.escolhas));
    if (resposta.filtro >= 0 && std::cmp_less(resposta.filtro, a.filtros.size())) {
      r.emplace("current_filter", sdbus::Variant(a.filtros[static_cast<std::size_t>(resposta.filtro)]));
    }
  }
  try {
    a.resultado.returnResults(resposta.ok ? kEscolheu : kCancelou, r);
  } catch (const std::exception& e) {
    kLog.warn("resposta não entregue: {}", e.what());
  }
}
