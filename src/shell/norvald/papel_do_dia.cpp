#include "shell/norvald/papel_do_dia.h"

#include "config/config_service.h"
#include "core/deferred_call.h"
#include "core/log.h"
#include "shell/norvald/sol_do_dia.h"
#include "shell/wallpaper/wallpaper.h"
#include "theme/image_loader.h"
#include "theme/palette_generator.h"
#include "theme/scheme.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <thread>
#include <tuple>
#include <unordered_map>
#include <initializer_list>

namespace norvald {

  namespace {

    constexpr Logger kLog("papel");
    namespace fs = std::filesystem;

    fs::path casa() {
      const char* h = std::getenv("HOME");
      return h != nullptr ? fs::path(h) : fs::path("/");
    }

    // as imagens ficam no repositório da distro (o mesmo lugar que o papel.py usava)
    fs::path fundo() { return casa() / "norvald-distro" / "ref" / "fundo"; }

    fs::path arquivoEstado() { return casa() / ".config" / "norvald" / "papel.json"; }

    std::uint32_t lerHex(const std::string& s) {
      std::string h = s;
      if (!h.empty() && h.front() == '#') {
        h.erase(0, 1);
      }
      if (h.size() != 6) {
        return 0;
      }
      return static_cast<std::uint32_t>(std::strtoul(h.c_str(), nullptr, 16));
    }

    // HSL do protótipo (hsl() e hexh()), em 0..1
    struct Hsl {
      double h, s, l;
    };

    Hsl paraHsl(std::uint32_t rgb) {
      const double r = ((rgb >> 16) & 0xFF) / 255.0;
      const double g = ((rgb >> 8) & 0xFF) / 255.0;
      const double b = (rgb & 0xFF) / 255.0;
      const double mx = std::max({r, g, b});
      const double mn = std::min({r, g, b});
      const double l = (mx + mn) / 2.0;
      double h = 0.0;
      double s = 0.0;
      if (mx != mn) {
        const double d = mx - mn;
        s = l > 0.5 ? d / (2.0 - mx - mn) : d / (mx + mn);
        if (mx == r) {
          h = (g - b) / d + (g < b ? 6.0 : 0.0);
        } else if (mx == g) {
          h = (b - r) / d + 2.0;
        } else {
          h = (r - g) / d + 4.0;
        }
        h /= 6.0;
      }
      return {h, s, l};
    }

    std::uint32_t deHsl(double h, double s, double l) {
      const auto f = [&](double n) {
        const double k = std::fmod(n + h * 12.0, 12.0);
        const double a = s * std::min(l, 1.0 - l);
        const double v = l - a * std::max(-1.0, std::min({k - 3.0, 9.0 - k, 1.0}));
        return static_cast<std::uint32_t>(std::lround(255.0 * v)) & 0xFFU;
      };
      return (f(0) << 16) | (f(8) << 8) | f(4);
    }

    Papel comHoras(std::string id, std::string nome, std::string colecao, const fs::path& base, const std::string& ext,
                   std::uint32_t cor, std::string autor, std::string licenca) {
      Papel p{.id = std::move(id), .nome = std::move(nome), .colecao = std::move(colecao)};
      static constexpr const char* sufixo[] = {"amanhecer", "dia", "entardecer", "noite"};
      for (std::size_t i = 0; i < 4; ++i) {
        p.horas[i] = (base.string() + "-" + sufixo[i] + ext);
      }
      p.cor = cor;
      p.autor = std::move(autor);
      p.licenca = std::move(licenca);
      p.muda = true;
      return p;
    }

    Papel fixo(std::string id, std::string nome, std::string colecao, const fs::path& img, std::uint32_t cor) {
      Papel p{.id = std::move(id), .nome = std::move(nome), .colecao = std::move(colecao)};
      p.horas = {img.string(), img.string(), img.string(), img.string()};
      p.cor = cor;
      return p;
    }

    int horaLocal() {
      const std::time_t t = std::time(nullptr);
      std::tm tm{};
      localtime_r(&t, &tm);
      return tm.tm_hour;
    }

  } // namespace

  const std::array<Colecao, 2>& colecoes() {
    static const std::array<Colecao, 2> c{{
        {"sedas", "Sedas", "mudam com a hora"},
        {"fotos", "Fotos", "as salvas em Imagens"},
    }};
    return c;
  }

  Periodo periodoDaHora(int hora) noexcept {
    if (hora >= 5 && hora < 8) {
      return Periodo::Amanhecer;
    }
    if (hora >= 8 && hora < 17) {
      return Periodo::Dia;
    }
    if (hora >= 17 && hora < 19) {
      return Periodo::Entardecer;
    }
    return Periodo::Noite;
  }

  std::array<std::pair<std::uint32_t, std::uint32_t>, 4> variacoesDaCor(std::uint32_t rgb) {
    const Hsl c = paraHsl(rgb);
    const std::array<std::pair<double, double>, 4> hs{{
        {c.h, std::max(0.38, c.s)},
        {c.h, 0.16},
        {c.h, std::min(0.75, c.s * 1.5)},
        {std::fmod(c.h + 0.09, 1.0), std::max(0.40, c.s)},
    }};
    std::array<std::pair<std::uint32_t, std::uint32_t>, 4> out{};
    for (std::size_t i = 0; i < 4; ++i) {
      out[i] = {deHsl(hs[i].first, hs[i].second, 0.70), deHsl(hs[i].first, hs[i].second, 0.86)};
    }
    return out;
  }

  const std::array<std::uint32_t, 5>& coresFixas() {
    static const std::array<std::uint32_t, 5> c{kCobreTema, 0xc0795c, 0xdca774, 0x8fb0d9, 0xc9a3d6};
    return c;
  }

  std::string hexDe(std::uint32_t rgb) {
    char b[8];
    std::snprintf(b, sizeof b, "#%06x", rgb & 0xFFFFFFU);
    return b;
  }

  PapelDoDia::PapelDoDia(ConfigService* config, Wallpaper* wallpaper) : m_config(config), m_wallpaper(wallpaper) {
    montarCatalogo();
  }

  PapelDoDia::~PapelDoDia() { *m_vivo = false; }

  void PapelDoDia::montarCatalogo() {
    // 15/12, ele: "prefiro um conjunto de gradientes de diferentes cores e as imagens que já estão salvas"; "a do saga".
    const fs::path f = fundo();
    // Sedas: o tecido do papel do Saga (pedido dele) em 8 cores, 4 versões cada (os/ferramentas/sedas.py)
    if (std::ifstream in(f / "sedas" / "sedas.json"); in) {
      const auto j = nlohmann::json::parse(in, nullptr, false);
      if (j.is_array()) {
        for (const auto& it : j) {
          const std::string id = it.is_object() ? it.value("id", std::string()) : std::string();
          if (id.empty() || !fs::exists(f / "sedas" / (id + "-dia.jpg"))) {
            continue;
          }
          m_catalogo.push_back(comHoras("seda-" + id, it.value("n", id), "sedas", f / "sedas" / id, ".jpg",
                                        lerHex(it.value("cor", std::string())), "Norvald Saga", "nossa"));
        }
      }
    }
    // Fotos: as que já estão salvas (pasta de papéis) mais a floresta e o cavaleiro. Do fotos.json vêm o nome,
    // a miniatura, a cor e o crédito de cada foto do Wikimedia, casados pelo nome do arquivo original.
    const fs::path pasta = casa() / "Imagens" / "papeis-norvald";
    fs::path derivadas = pasta / "derivadas";
    if (!fs::exists(derivadas / "fotos.json")) {
      derivadas = f / "fotos";
    }
    std::unordered_map<std::string, nlohmann::json> fichas;
    if (std::ifstream in(derivadas / "fotos.json"); in) {
      const auto j = nlohmann::json::parse(in, nullptr, false);
      if (j.is_array()) {
        for (const auto& it : j) {
          if (it.is_object() && it.contains("original")) {
            fichas[it.value("original", std::string())] = it;
          }
        }
      }
    }
    for (const auto& [id, nome, arq, cor] : std::initializer_list<std::tuple<const char*, const char*, const char*, std::uint32_t>>{
             {"floresta", "Floresta", "floresta-16x10.jpg", 0xa2dd88}, {"cavaleiro", "Cavaleiro", "cavaleiro-16x10.jpg", 0xd095d0}}) {
      if (fs::exists(f / arq)) {
        m_catalogo.push_back(fixo(id, nome, "fotos", f / arq, cor));
      }
    }
    std::vector<fs::path> salvas;
    std::error_code ec;
    for (const auto& ent : fs::directory_iterator(pasta, ec)) {
      std::string ext = ent.path().extension().string();
      std::ranges::transform(ext, ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
      if (ent.is_regular_file() && (ext == ".jpg" || ext == ".jpeg" || ext == ".png" || ext == ".webp")) {
        salvas.push_back(ent.path());
      }
    }
    std::ranges::sort(salvas);
    for (const auto& caminho : salvas) {
      const std::string arq = caminho.filename().string();
      Papel p = fixo("foto:" + arq, caminho.stem().string(), "fotos", caminho, 0);
      if (const auto it = fichas.find(arq); it != fichas.end()) {
        const auto& j = it->second;
        p.nome = j.value("n", p.nome);
        p.mini = (derivadas / j.value("mini", std::string())).string();
        // a mesma foto em 2560 px: a original passa de 6000 px e pesa na troca
        if (const fs::path tela = derivadas / j.value("tela", std::string()); fs::is_regular_file(tela)) {
          p.horas = {tela.string(), tela.string(), tela.string(), tela.string()};
        }
        p.cor = lerHex(j.value("c1", std::string()));
        p.autor = j.value("autor", std::string());
        p.licenca = j.value("licenca", std::string());
      }
      m_catalogo.push_back(std::move(p));
    }
  }

  void PapelDoDia::iniciar() {
    ler();
    conferir();
    // a cada minuto basta: a troca de período é na hora cheia e o papel trocado por fora aparece aqui
    m_relogio.startRepeating(std::chrono::minutes(1), [this] { conferir(); });
  }

  const Papel* PapelDoDia::escolhido() const {
    for (const auto& p : m_catalogo) {
      if (p.id == m_papel) {
        return &p;
      }
    }
    return nullptr;
  }

  void PapelDoDia::definirLocal(std::optional<double> latitude, std::optional<double> longitude) {
    m_latitude = latitude;
    m_longitude = longitude;
  }

  // 20/12/2026: "Segue o dia" prometia o nascer e o pôr do sol daqui e usava horas fixas. Com coordenadas (as do
  // [location] ou as que a casca resolveu), o período sai do sol; sem elas, as horas fixas de antes.
  Periodo PapelDoDia::periodoAgora() const {
    std::optional<double> lat = m_latitude;
    std::optional<double> lon = m_longitude;
    if (m_config != nullptr) {
      const auto& loc = m_config->config().location;
      if (loc.latitude.has_value() && loc.longitude.has_value()) {
        lat = loc.latitude;
        lon = loc.longitude;
      }
    }
    if (lat.has_value() && lon.has_value()) {
      const std::time_t t = std::time(nullptr);
      std::tm tm{};
      localtime_r(&t, &tm);
      const auto sol = SolDoDia::calcular(tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, *lat, *lon,
                                          static_cast<int>(tm.tm_gmtoff));
      if (sol.has_value()) {
        return SolDoDia::periodo(tm.tm_hour * 60.0 + tm.tm_min, *sol);
      }
    }
    return periodoDaHora(horaLocal());
  }

  std::string PapelDoDia::imagemAgora() const {
    if (m_papel.rfind("fixo:", 0) == 0) {
      return m_papel.substr(5);
    }
    const Papel* p = escolhido();
    if (p == nullptr) {
      return {};
    }
    // "Sempre escuro": a imagem da noite, o papel não muda
    const Periodo per = m_segue ? periodoAgora() : Periodo::Noite;
    return p->horas[static_cast<std::size_t>(per)];
  }

  void PapelDoDia::ler() {
    m_papel = "floresta";
    // nomes que o papel.py gravava e saíram do catálogo em 15/12 caem na floresta, sem quebrar
    if (std::ifstream in(arquivoEstado()); in) {
      const auto j = nlohmann::json::parse(in, nullptr, false);
      if (j.is_object()) {
        m_papel = j.value("papel", m_papel);
        m_ultimo = j.value("ultimo", std::string());
        m_segue = j.value("segue", true);
        m_variacao = j.value("variacao", kVariacaoFixa);
        m_corFixa = lerHex(j.value("cor_fixa", hexDe(m_corFixa)));
      }
    }
    if (m_papel.rfind("fixo:", 0) != 0 && escolhido() == nullptr) {
      m_papel = "floresta";
    }
  }

  void PapelDoDia::gravar() const {
    const fs::path arq = arquivoEstado();
    std::error_code ec;
    fs::create_directories(arq.parent_path(), ec);
    const fs::path novo = arq.string() + ".novo";
    {
      std::ofstream out(novo, std::ios::trunc);
      if (!out) {
        kLog.warn("não deu para gravar {}", arq.string());
        return;
      }
      nlohmann::json j{{"papel", m_papel}, {"ultimo", m_ultimo},       {"segue", m_segue},
                       {"variacao", m_variacao}, {"cor_fixa", hexDe(m_corFixa)}};
      out << j.dump(1);
    }
    fs::rename(novo, arq, ec);
  }

  void PapelDoDia::conferir() {
    if (m_wallpaper == nullptr) {
      return;
    }
    // a pessoa trocou o papel por fora (seletor da Noctalia, "Próximo"): respeita e vira fixo
    const std::string naTela = m_wallpaper->currentPath();
    if (!m_ultimo.empty() && !naTela.empty() && naTela != m_ultimo && !m_wallpaper->changeInProgress()) {
      m_papel = "fixo:" + naTela;
      m_ultimo = naTela;
      gravar();
      medirCor();
      if (aoMudar) {
        aoMudar();
      }
      return;
    }
    const std::string alvo = imagemAgora();
    if (!alvo.empty() && alvo != naTela) {
      aplicar();
    } else if (m_corMedidaDe != alvo) {
      medirCor();
    }
  }

  void PapelDoDia::aplicar() {
    const std::string alvo = imagemAgora();
    if (alvo.empty() || m_wallpaper == nullptr) {
      return;
    }
    if (!m_wallpaper->applyWallpaperImage(std::nullopt, alvo)) {
      kLog.warn("papel não aplicado: {}", alvo);
      return;
    }
    m_ultimo = alvo;
    gravar();
    medirCor();
    if (aoMudar) {
      aoMudar();
    }
  }

  void PapelDoDia::escolher(const std::string& id) {
    m_papel = id;
    aplicar();
  }

  void PapelDoDia::escolherImagem(const std::string& caminho) {
    m_papel = "fixo:" + caminho;
    aplicar();
  }

  void PapelDoDia::seguirODia(bool segue) {
    m_segue = segue;
    aplicar();
    gravar();
  }

  void PapelDoDia::usarVariacao(int i) {
    m_variacao = std::clamp(i, 0, 3);
    gravar();
    aplicarCor();
  }

  void PapelDoDia::usarCorFixa(std::uint32_t rgb) {
    m_variacao = -1;
    m_corFixa = rgb;
    gravar();
    aplicarCor();
  }

  void PapelDoDia::medirCor() {
    const std::string alvo = imagemAgora();
    m_corMedidaDe = alvo;
    if (const Papel* p = escolhido(); p != nullptr && p->cor != 0) {
      m_corMedida = p->cor;
      aplicarCor();
      return;
    }
    if (alvo.empty()) {
      return;
    }
    // imagem solta: tira a cor viva dela numa thread (decodificar uma foto 4K leva ~100 ms)
    std::weak_ptr<bool> vivo = m_vivo;
    std::thread([this, vivo, alvo] {
      std::uint32_t cor = 0;
      if (auto img = noctalia::theme::loadAndResize(alvo, noctalia::theme::Scheme::Content); img) {
        if (auto pal = noctalia::theme::generate(img->rgb, noctalia::theme::Scheme::Content); pal) {
          if (const auto it = pal->dark.find("primary"); it != pal->dark.end()) {
            cor = it->second & 0xFFFFFFU;
          }
        }
      }
      DeferredCall::callLater([this, vivo, alvo, cor] {
        const auto v = vivo.lock();
        if (!v || !*v || alvo != m_corMedidaDe || cor == 0) {
          return;
        }
        m_corMedida = cor;
        aplicarCor();
        if (aoMudar) {
          aoMudar();
        }
      });
    }).detach();
  }

  void PapelDoDia::aplicarCor() {
    if (m_config == nullptr) {
      return;
    }
    std::string spec;
    if (m_variacao < 0) {
      spec = hexDe(m_corFixa);
    } else if (m_corMedida != 0) {
      const auto v = variacoesDaCor(m_corMedida)[static_cast<std::size_t>(m_variacao)];
      spec = hexDe(v.first) + "," + hexDe(v.second);
    } else {
      return;
    }
    if (m_config->config().theme.accent != spec) {
      (void)m_config->setOverride({"theme", "accent"}, spec);
    }
  }

} // namespace norvald
