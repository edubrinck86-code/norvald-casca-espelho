#pragma once

// Norvald: a prateleira, a gaveta da esquerda que aparece quando o mouse encosta na borda e se recolhe quando ele sai. É a
// página de Downloads (o que chegou por último e as capturas), do que a pessoa guardou e do que foi copiado. Clicar num
// arquivo mostra o que dá para fazer com ele. Secretária, e-mail e PDF voltam quando os apps forem ligados (27/12/2026).

#include "core/timer_manager.h"
#include "shell/control_center/control_center_services.h"
#include "shell/norvald/downloads_lista.h"
#include "shell/panel/panel.h"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

class Button;
class Flex;
class ScrollView;

namespace norvald {

  class Prateleira : public Panel {
  public:
    static constexpr const char* kPainel = "prateleira";

    explicit Prateleira(const ControlCenterServices& servicos);

    void create() override;
    void onOpen(std::string_view contexto) override;
    void onClose() override;
    void onPonteiro(bool dentro) override;

    float preferredWidth() const override { return scaled(326.0F + kSombra); }
    float preferredHeight() const override { return scaled(610.0F + 2.0F * kSombra); }
    std::string panelScreenPosition() const override { return "center_left"; }
    bool hasDecoration() const override { return false; }

  private:
    static constexpr float kSombra = 22.0F;

    void doLayout(Renderer& renderer, float largura, float altura) override;
    void doUpdate(Renderer& renderer) override;
    void olhar(); // o que mudou nas pastas e no que foi copiado; só redesenha se mudou
    void refazer();
    void redesenhar();
    void avisar(std::string frase);
    void porArquivo(Flex& lista, const std::string& caminho, const std::string& nome, const std::string& detalhe);
    void porCopiados(Flex& lista);
    std::unique_ptr<Flex> acoes(const std::string& caminho);
    void levar(const std::string& caminho);

    ControlCenterServices m_svc;
    std::filesystem::path m_downloads;
    std::filesystem::path m_imagens;
    std::vector<ItemRecente> m_recentes;
    std::vector<std::string> m_guardados;
    std::string m_escolhido; // o arquivo com as ações à vista
    std::string m_aviso;
    std::uint64_t m_copiasVistas = 0;
    bool m_sujo = true;
    bool m_mostrouAcoes = false; // o mesmo arquivo pode estar em duas partes
    Timer m_fecha;
    Timer m_vigia; // só com a gaveta aberta
    std::shared_ptr<void> m_vivo = std::make_shared<int>(0);
    Flex* m_raiz = nullptr;
    Flex* m_corpo = nullptr;
    Flex* m_pedra = nullptr;
    ScrollView* m_rolagem = nullptr;
  };

} // namespace norvald
