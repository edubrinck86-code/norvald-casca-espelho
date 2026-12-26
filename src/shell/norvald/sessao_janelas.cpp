#include "shell/norvald/sessao_janelas.h"

#include "compositors/wayfire/wayfire_pedido.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <sys/stat.h>
#include <utility>

namespace norvald {

  namespace {

    using namespace std::chrono_literals;
    using Relogio = std::chrono::steady_clock;

    constexpr auto kPassoReabrindo = 400ms;
    constexpr auto kPassoVigia = 5s;
    constexpr auto kEntreApps = 1s;       // um de cada vez: o Mac dele tem 2 núcleos e a entrada já é pesada
    constexpr auto kEsperaSites = 6s;     // tempo de o Chrome trazer sozinho os sites instalados
    constexpr auto kPrazoReabrir = 60s;   // app que não abriu até aqui não segura mais o retrato novo
    constexpr auto kPausaDespedida = 60s; // se a pessoa cancelar a saída, a vigia volta

    std::string casa() {
      const char* h = std::getenv("HOME");
      return h != nullptr ? h : "";
    }

    nlohmann::json lerArquivo(const std::string& caminho) {
      std::ifstream f(caminho);
      if (!f) return nullptr;
      auto j = nlohmann::json::parse(f, nullptr, false);
      return j.is_discarded() ? nlohmann::json(nullptr) : j;
    }

    std::optional<nlohmann::json> pedir(const char* metodo, nlohmann::json dados = nlohmann::json::object()) {
      return compositors::wayfire::pedir({{"method", metodo}, {"data", std::move(dados)}});
    }

    // verdadeiro só na primeira vez em que a casca abre nesta sessão do Wayfire (o soquete dele nasce com ela)
    bool primeiraVezNaSessao() {
      const char* soquete = std::getenv("WAYFIRE_SOCKET");
      const char* run = std::getenv("XDG_RUNTIME_DIR");
      struct stat st{};
      if (soquete == nullptr || run == nullptr || ::stat(soquete, &st) != 0) return false;
      const std::string marca = std::string(soquete) + " " + std::to_string(st.st_mtim.tv_sec) + "." +
          std::to_string(st.st_mtim.tv_nsec);
      const std::string arquivo = std::string(run) + "/norvald-sessao-reaberta";
      std::string antes;
      if (std::ifstream f(arquivo); f) std::getline(f, antes);
      if (antes == marca) return false;
      std::ofstream o(arquivo, std::ios::trunc);
      o << marca << "\n";
      o.close();
      return !o.fail(); // sem marca, reabriria a cada atualização da casca
    }

  } // namespace

  std::string SessaoJanelas::caminhoEscolha() { return casa() + "/.config/norvald/sessao.json"; }
  std::string SessaoJanelas::caminhoRetrato() { return casa() + "/.local/state/noctalia/sessao-janelas.json"; }

  bool SessaoJanelas::lerAtiva(const std::string& arquivo) {
    const auto j = lerArquivo(arquivo);
    const auto it = j.is_object() ? j.find("reabrir") : j.end();
    return !j.is_object() || it == j.end() || !it->is_boolean() || it->get<bool>();
  }

  bool SessaoJanelas::gravarAtiva(bool ativa, const std::string& arquivo) {
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(arquivo).parent_path(), ec);
    std::ofstream o(arquivo, std::ios::trunc);
    o << nlohmann::json{{"reabrir", ativa}}.dump(2) << "\n";
    o.close();
    return !o.fail();
  }

  SessaoJanelas::SessaoJanelas(Abrir abrir) : m_abrir(std::move(abrir)) {}

  void SessaoJanelas::iniciar() {
    if (std::getenv("WAYFIRE_SOCKET") == nullptr) return;
    m_gravado = sessao::deJson(lerArquivo(caminhoRetrato()));
    m_inicio = Relogio::now();
    // sem nenhuma janela aberta: se já há, é a casca que chegou depois (atualização), não a pessoa que entrou
    const auto saidas = sessao::lerSaidas(pedir("window-rules/list-outputs").value_or(nullptr));
    const auto agora = sessao::lerJanelas(pedir("window-rules/list-views").value_or(nullptr), saidas);
    if (primeiraVezNaSessao() && agora.empty() && !m_gravado.empty() && lerAtiva()) {
      m_reabrindo = true;
      m_faltam = m_gravado;
      m_abrirDepois = sessao::appsAAbrir(m_gravado);
      m_proximaAbertura = m_inicio + kEntreApps;
    }
    m_timer.startRepeating(m_reabrindo ? std::chrono::milliseconds(kPassoReabrindo) : kPassoVigia, [this] { passo(); });
  }

  void SessaoJanelas::despedir() {
    if (!m_reabrindo) {
      const auto saidas = sessao::lerSaidas(pedir("window-rules/list-outputs").value_or(nullptr));
      if (const auto v = pedir("window-rules/list-views"); v && !saidas.empty()) gravar(sessao::lerJanelas(*v, saidas));
    }
    m_paradoAte = Relogio::now() + kPausaDespedida;
  }

  void SessaoJanelas::passo() {
    if (Relogio::now() < m_paradoAte) return;
    const auto o = pedir("window-rules/list-outputs");
    const auto v = o ? pedir("window-rules/list-views") : std::nullopt;
    if (!v) return;
    const auto saidas = sessao::lerSaidas(*o);
    if (saidas.empty() || !v->is_array()) return; // telas apagadas ou trocando: nada a concluir
    auto agora = sessao::lerJanelas(*v, saidas);
    if (m_reabrindo) {
      reabrir(agora, saidas);
    } else {
      vigiar(std::move(agora));
    }
  }

  void SessaoJanelas::reabrir(const std::vector<sessao::Janela>& agora, const std::vector<sessao::Saida>& saidas) {
    const auto hora = Relogio::now();

    // as encaixadas já mediram: vão para o workspace delas
    for (auto& p : m_emLugar) {
      if (--p.espera > 0) continue;
      const auto j = std::ranges::find(agora, p.id, &sessao::Janela::id);
      if (j == agora.end()) continue;
      const auto s = std::ranges::find(saidas, j->saida, &sessao::Saida::nome);
      if (s == saidas.end()) continue;
      (void)pedir("window-rules/configure-view", {{"id", p.id}, {"geometry", sessao::posicao(p.guardada, *s, *j)}});
      if (p.guardada.minimizada) (void)pedir("wm-actions/set-minimized", {{"view_id", p.id}, {"state", true}});
    }
    std::erase_if(m_emLugar, [](const EmLugar& p) { return p.espera <= 0; });

    for (const auto& j : agora) {
      if (!m_vistas.insert(j.id).second) continue;
      if (auto lugar = sessao::tomarLugar(m_faltam, j.app)) porNoLugar(j, saidas, std::move(*lugar));
    }

    if (!m_abrirDepois.empty() && hora >= m_proximaAbertura) {
      const std::string app = m_abrirDepois.front();
      if (sessao::siteDoChrome(app) && hora < m_inicio + kEsperaSites) {
        m_proximaAbertura = m_inicio + kEsperaSites;
      } else {
        m_abrirDepois.erase(m_abrirDepois.begin());
        if (std::ranges::find(agora, app, &sessao::Janela::app) == agora.end()) {
          m_abrir(app);
          m_proximaAbertura = hora + kEntreApps;
        }
      }
    }

    if ((m_faltam.empty() && m_abrirDepois.empty() && m_emLugar.empty()) || hora >= m_inicio + kPrazoReabrir) {
      m_reabrindo = false;
      m_faltam.clear();
      m_abrirDepois.clear();
      m_emLugar.clear();
      m_timer.startRepeating(kPassoVigia, [this] { passo(); });
    }
  }

  void SessaoJanelas::porNoLugar(
      const sessao::Janela& nova, const std::vector<sessao::Saida>& saidas, sessao::Janela guardada
  ) {
    // a tela dela pode não estar ligada hoje: fica na que nasceu, no workspace de sempre
    auto s = std::ranges::find(saidas, guardada.saida, &sessao::Saida::nome);
    if (s == saidas.end()) s = std::ranges::find(saidas, nova.saida, &sessao::Saida::nome);
    if (s == saidas.end()) return;
    if (s->nome != nova.saida) (void)pedir("window-rules/configure-view", {{"id", nova.id}, {"output_id", s->id}});
    if (const char* encaixe = sessao::encaixeDe(guardada.bordas)) {
      (void)pedir(encaixe, {{"view_id", nova.id}, {"output_id", s->id}});
    }
    // sempre num passo seguinte: app que acabou de nascer ainda ajusta o próprio tamanho
    m_emLugar.push_back({.guardada = std::move(guardada), .id = nova.id, .espera = 2});
  }

  void SessaoJanelas::vigiar(std::vector<sessao::Janela> agora) {
    if (sessao::mesmoRetrato(agora, m_gravado)) {
      m_encolheuPara.reset();
      return;
    }
    // menos janelas pode ser o sistema desligando e fechando uma a uma: só vale se ficar igual por mais um passo
    if (agora.size() < m_gravado.size() && m_encolheuPara != agora.size()) {
      m_encolheuPara = agora.size();
      return;
    }
    m_encolheuPara.reset();
    gravar(agora);
  }

  void SessaoJanelas::gravar(const std::vector<sessao::Janela>& janelas) {
    const std::string destino = caminhoRetrato();
    const std::string novo = destino + ".novo";
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(destino).parent_path(), ec);
    {
      std::ofstream o(novo, std::ios::trunc);
      o << sessao::paraJson(janelas).dump(2) << "\n";
      o.close();
      if (o.fail()) return;
    }
    std::filesystem::permissions(novo, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write, ec);
    std::filesystem::rename(novo, destino, ec);
    if (!ec) m_gravado = janelas;
  }

  void reajustarMaximizadas() {
    const auto saidas = pedir("window-rules/list-outputs");
    const auto janelas = saidas ? pedir("window-rules/list-views") : std::nullopt;
    if (!janelas) return;
    for (auto& acerto : sessao::acertosDeMaximizada(*janelas, *saidas)) {
      (void)pedir("window-rules/configure-view", std::move(acerto));
    }
  }

} // namespace norvald
