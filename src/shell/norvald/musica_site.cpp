#include "shell/norvald/musica_site.h"

#include "dbus/mpris/mpris_service.h"

#include <algorithm>
#include <nlohmann/json.hpp>
#include <sdbus-c++/sdbus-c++.h>

namespace norvald {
  namespace {
    constexpr const char* kNome = "br.com.norvald.Musica";
    constexpr const char* kCaminho = "/br/com/norvald/Musica";

    bool ehEsseSite(const MprisPlayerInfo& player, const EstadoDoSite& site) {
      // só o título não basta: na troca de faixa os dois lados mudam em momentos diferentes
      return player.busName.contains("chrom")
          && (site.titulo == player.title || (site.tocando && player.playbackStatus == "Playing"));
    }
  } // namespace

  std::optional<EstadoDoSite> lerEstadoDoSite(const std::string& json) {
    const auto j = nlohmann::json::parse(json, nullptr, false);
    if (!j.is_object()) {
      return std::nullopt;
    }
    try {
      EstadoDoSite e;
      e.repetir = j.value("repetir", nlohmann::json()).is_string() ? j.at("repetir").get<std::string>() : "";
      e.modos = j.value("modos", std::vector<std::string>{});
      e.titulo = j.value("titulo", "");
      e.tocando = j.value("tocando", false);
      e.posicao = j.value("posicao", 0.0);
      e.duracao = j.value("duracao", 0.0);
      e.em = j.value("em", std::int64_t{0});
      return std::ranges::contains(e.modos, e.repetir) ? std::optional(e) : std::nullopt;
    } catch (const nlohmann::json::exception&) {
      return std::nullopt;
    }
  }

  MprisPlayerInfo comSite(MprisPlayerInfo player, const std::optional<EstadoDoSite>& site) {
    if (site && ehEsseSite(player, *site)) {
      player.temLoop = true;
      player.loopStatus = site->repetir == "faixa" ? "Track" : site->repetir == "lista" ? "Playlist" : "None";
    }
    return player;
  }

  double posicaoDoSite(const EstadoDoSite& site, std::int64_t agoraMs) {
    const double passou = site.tocando ? static_cast<double>(std::max<std::int64_t>(0, agoraMs - site.em)) / 1000.0 : 0.0;
    return std::clamp(site.posicao + passou, 0.0, std::max(0.0, site.duracao));
  }

  std::string proximoModoDoSite(const EstadoDoSite& site) {
    static const std::vector<std::string> kVolta{"nao", "lista", "faixa"};
    const auto i = std::ranges::find(kVolta, site.repetir) - kVolta.begin();
    for (std::size_t n = 1; n <= kVolta.size(); ++n) {
      const auto& modo = kVolta[(static_cast<std::size_t>(i) + n) % kVolta.size()];
      if (std::ranges::contains(site.modos, modo)) {
        return modo;
      }
    }
    return "nao";
  }

  MusicaSite& MusicaSite::instancia() {
    static MusicaSite unica;
    return unica;
  }
  MusicaSite::~MusicaSite() = default;

  void MusicaSite::ligar(sdbus::IConnection& barramento, std::function<void()> aoMudar) {
    m_aoMudar = std::move(aoMudar);
    try {
      m_musica = sdbus::createProxy(barramento, sdbus::ServiceName{kNome}, sdbus::ObjectPath{kCaminho});
      m_musica->uponSignal("Mudou").onInterface(kNome).call([this](const std::string& json) { receber(json); });
      m_barramento = sdbus::createProxy(barramento, sdbus::ServiceName{"org.freedesktop.DBus"},
                                        sdbus::ObjectPath{"/org/freedesktop/DBus"});
      m_barramento->uponSignal("NameOwnerChanged")
          .onInterface("org.freedesktop.DBus")
          .call([this](const std::string& nome, const std::string&, const std::string& novo) {
            if (nome != kNome) {
              return;
            }
            novo.empty() ? receber("") : perguntar(); // a última aba de música fechou, ou a primeira abriu
          });
      perguntar();
    } catch (const sdbus::Error&) {
      m_musica.reset();
      m_barramento.reset();
    }
  }

  void MusicaSite::perguntar() {
    m_musica->callMethodAsync("Estado").onInterface(kNome).uponReplyInvoke(
        [this](std::optional<sdbus::Error> erro, const std::string& json) {
          if (!erro) {
            receber(json);
          }
        }
    );
  }

  void MusicaSite::receber(const std::string& json) {
    m_estado = lerEstadoDoSite(json);
    if (m_aoMudar) {
      m_aoMudar();
    }
  }

  bool MusicaSite::vale(const MprisPlayerInfo& player) const { return m_estado && ehEsseSite(player, *m_estado); }

  void MusicaSite::alternar() {
    if (!m_musica || !m_estado) {
      return;
    }
    // a tela só muda quando o site confirmar, pelo sinal
    m_musica->callMethodAsync("Mudar")
        .onInterface(kNome)
        .withArguments(proximoModoDoSite(*m_estado))
        .uponReplyInvoke([](std::optional<sdbus::Error>) {});
  }

} // namespace norvald
