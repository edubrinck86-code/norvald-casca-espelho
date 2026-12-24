#pragma once

// 24/12/2026 (ele: "alguma forma de otimizar a memória com apps abertos? talvez melhorar a comunicação da casca com o
// linux"): a casca sabe o que está à vista, o Linux não. Parte pura: quais apps passaram tempo demais escondidos.

#include <chrono>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace norvald {

  class AppsEsquecidosLogica {
  public:
    struct Observado {
      int pid = 0;
      bool aVista = false;  // alguma janela dele num espaço à mostra
      bool poupado = false; // nunca mexer
    };
    static constexpr std::chrono::minutes kPrazo{15};

    // de um app com várias janelas, basta uma à vista (ou poupada) para valer pelo app todo
    [[nodiscard]] static std::vector<Observado> porApp(const std::vector<Observado>& janelas);
    // os que venceram o prazo e ainda não cederam desde que sumiram da vista
    [[nodiscard]] std::vector<int> vencidos(const std::vector<Observado>& apps, std::chrono::seconds agora);
    void cedeu(int pid);

    // site de conversa instalado: perder a chegada de uma mensagem é pior que gastar memória
    [[nodiscard]] static bool poupar(std::string_view app);
    // livre abaixo de 35% do total; com folga, recolher só deixaria a volta ao app mais lenta
    [[nodiscard]] static bool apertado(long long disponivelKb, long long totalKb);
    // só o grupo próprio de um app: nunca a sessão, onde moram o Wayfire e a casca
    [[nodiscard]] static bool grupoDeApp(std::string_view grupo);

  private:
    struct Sumico {
      std::chrono::seconds desde{};
      bool cedeu = false;
    };
    std::map<int, Sumico> m_escondidos;
  };

} // namespace norvald
