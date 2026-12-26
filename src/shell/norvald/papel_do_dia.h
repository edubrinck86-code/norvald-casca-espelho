#pragma once

// Norvald OS (15/12/2026): o papel de parede que muda com a hora e a cor de destaque que sai dele, nativos.
// Substitui o papel.py (timer do systemd a cada 10 min), que era script fazendo coisa visível. Os períodos são os do
// protótipo v2 (amanhecer, dia, entardecer, noite); desde 20/12 vêm do nascer e do pôr do sol (sol_do_dia.h), e as
// horas fixas 5–8, 8–17, 17–19 só valem sem coordenadas.
// "Segue o dia" troca a imagem pela hora; "Sempre escuro" fica na imagem da noite. A interface fica sempre escura.
// Estado em ~/.config/norvald/papel.json, compatível com o que o papel.py gravava ("papel", "ultimo").

#include "core/timer_manager.h"

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class ConfigService;
class Wallpaper;

namespace norvald {

  enum class Periodo : std::uint8_t { Amanhecer, Dia, Entardecer, Noite };

  struct Papel {
    std::string id;
    std::string nome;
    std::string colecao;              // "sedas" ou "fotos"
    std::array<std::string, 4> horas; // um caminho por período; papel fixo repete o mesmo
    std::string mini;                 // miniatura (vazia = a própria imagem)
    std::uint32_t cor = 0;            // a cor viva do papel (c1 do protótipo), 0xRRGGBB
    std::string autor;
    std::string licenca;
    bool muda = false;                // tem imagens diferentes por período
  };

  struct Colecao {
    const char* id;
    const char* nome;
    const char* sub;
  };

  // 15/12, decisão dele: sedas (gradientes no estilo do Saga) e as fotos salvas (as paisagens em desenho, o Bromo e o GNOME saíram)
  const std::array<Colecao, 2>& colecoes();

  [[nodiscard]] Periodo periodoDaHora(int hora) noexcept;

  // variações da cor tirada do papel (como as do ChromeOS): tom, neutra, viva, expressiva. Cada uma é o par
  // (destaque, destaque claro) em 0xRRGGBB, igual à função variacoes() do protótipo.
  [[nodiscard]] std::array<std::pair<std::uint32_t, std::uint32_t>, 4> variacoesDaCor(std::uint32_t rgb);
  // as cinco fixas do protótipo
  // cobre do v4, a 1ª cor fixa e o padrão do tema; variação < 0 quer dizer "cor fixa" (não "do papel")
  inline constexpr std::uint32_t kCobreTema = 0xc8834f;
  inline constexpr int kVariacaoFixa = -1;
  [[nodiscard]] const std::array<std::uint32_t, 5>& coresFixas();
  [[nodiscard]] std::string hexDe(std::uint32_t rgb);

  class PapelDoDia {
  public:
    PapelDoDia(ConfigService* config, Wallpaper* wallpaper);
    ~PapelDoDia();
    PapelDoDia(const PapelDoDia&) = delete;
    PapelDoDia& operator=(const PapelDoDia&) = delete;

    void iniciar();

    [[nodiscard]] const std::vector<Papel>& catalogo() const noexcept { return m_catalogo; }
    // o papel escolhido no catálogo, ou nullptr quando é uma imagem solta (escolhida no seletor da Noctalia)
    [[nodiscard]] const Papel* escolhido() const;
    [[nodiscard]] std::string imagemAgora() const;
    [[nodiscard]] Periodo periodoAgora() const;
    [[nodiscard]] bool segueODia() const noexcept { return m_segue; }
    // cor viva do papel de agora (do catálogo ou medida na imagem); 0 enquanto não mediu
    [[nodiscard]] std::uint32_t corDoPapel() const noexcept { return m_corMedida; }
    // -1 = cor fixa; 0..3 = variação da cor do papel
    [[nodiscard]] int variacao() const noexcept { return m_variacao; }
    [[nodiscard]] std::uint32_t corFixa() const noexcept { return m_corFixa; }

    // coordenadas resolvidas pela casca (IP ou endereço); as do [location] manual valem sem isto
    void definirLocal(std::optional<double> latitude, std::optional<double> longitude);

    void escolher(const std::string& id);
    void escolherImagem(const std::string& caminho);
    void seguirODia(bool segue);
    void usarVariacao(int i);
    void usarCorFixa(std::uint32_t rgb);

    // a página das Configurações se redesenha quando algo muda (cor medida, papel trocado)
    std::function<void()> aoMudar;

  private:
    void montarCatalogo();
    void ler();
    void gravar() const;
    void conferir(); // a cada minuto: período novo, ou papel trocado por fora
    void aplicar();
    void medirCor();
    void aplicarCor();

    ConfigService* m_config = nullptr;
    Wallpaper* m_wallpaper = nullptr;
    std::vector<Papel> m_catalogo;
    std::string m_papel;   // id do catálogo, ou "fixo:<caminho>"
    std::string m_ultimo;  // o último caminho que aplicamos
    std::optional<double> m_latitude;
    std::optional<double> m_longitude;
    bool m_segue = true;
    // 21/12/2026 (UX v4): o destaque padrão é o cobre (Fixas), não a cor do papel; "Do papel" segue como opção.
    int m_variacao = kVariacaoFixa;
    std::uint32_t m_corFixa = kCobreTema;
    std::uint32_t m_corMedida = 0;
    std::string m_corMedidaDe;
    Timer m_relogio;
    std::shared_ptr<bool> m_vivo = std::make_shared<bool>(true);
  };

} // namespace norvald
