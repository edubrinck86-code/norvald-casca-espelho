#pragma once

// 22/12/2026 (ele: "tem que conversar com o app que está tocando"): o Chrome não conta para fora se o site está
// repetindo. A nossa extensão conta, por br.com.norvald.Musica; aqui o player do Chrome ganha esse dado e passa a
// valer como qualquer outro que tenha repetição (Spotify instalado, por exemplo).

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

struct MprisPlayerInfo;
namespace sdbus {
  class IConnection;
  class IProxy;
} // namespace sdbus

namespace norvald {

  struct EstadoDoSite {
    std::string repetir; // nao, lista, faixa
    std::vector<std::string> modos;
    std::string titulo;
    bool tocando = false;
    double posicao = 0.0; // segundos, medidos em `em`
    double duracao = 0.0; // 0 = o site não disse
    std::int64_t em = 0;  // relógio, em ms
  };

  // nullopt se o site não disser a repetição ou o texto não for o esperado
  std::optional<EstadoDoSite> lerEstadoDoSite(const std::string& json);
  // O player com a repetição do site, se for do Chrome e for ele que toca; senão, igual ao que entrou.
  MprisPlayerInfo comSite(MprisPlayerInfo player, const std::optional<EstadoDoSite>& site);
  // Onde a faixa está agora, em segundos. O tempo do Chrome é o do áudio, e a Apple Music emenda várias faixas num só.
  double posicaoDoSite(const EstadoDoSite& site, std::int64_t agoraMs);
  // O próximo modo que o site aceita: não → lista → faixa → não, pulando o que ele não tem.
  std::string proximoModoDoSite(const EstadoDoSite& site);

  class MusicaSite {
  public:
    static MusicaSite& instancia();
    ~MusicaSite();

    void ligar(sdbus::IConnection& barramento, std::function<void()> aoMudar);
    [[nodiscard]] const std::optional<EstadoDoSite>& estado() const { return m_estado; }
    [[nodiscard]] bool vale(const MprisPlayerInfo& player) const;
    void alternar();

  private:
    void perguntar();
    void receber(const std::string& json);

    std::unique_ptr<sdbus::IProxy> m_musica;
    std::unique_ptr<sdbus::IProxy> m_barramento;
    std::optional<EstadoDoSite> m_estado;
    std::function<void()> m_aoMudar;
  };

} // namespace norvald
