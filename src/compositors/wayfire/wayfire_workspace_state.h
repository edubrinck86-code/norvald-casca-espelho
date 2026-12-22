#pragma once

#include "compositors/workspace_backend.h"

#include <cstdint>
#include <nlohmann/json_fwd.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace compositors::wayfire {

  // Estado de espaços de trabalho do Wayfire, montado só a partir das respostas JSON do IPC. O Wayfire 0.9 não
  // expõe ext-workspace: aqui nasce a mesma estrutura Workspace que o caminho ext-workspace alimenta, para a
  // ilha e o indicador não saberem de onde ela vem. Sem socket, para ser testado sem compositor.
  //
  // Nomes "1".."N" em ordem de linha (y * largura + x + 1): é a chave que EspacosNomes já usa no labwc.
  class WayfireWorkspaceState {
  public:
    // Resposta de "window-rules/list-outputs". Devolve false se não for a lista esperada (estado fica como estava).
    bool applyOutputs(const nlohmann::json& outputs);
    // Resposta de "window-rules/list-views". Chamar depois de applyOutputs.
    bool applyViews(const nlohmann::json& views);

    [[nodiscard]] std::vector<Workspace> all() const;
    [[nodiscard]] std::vector<Workspace> forOutput(const std::string& outputName) const;
    [[nodiscard]] std::unordered_map<std::string, std::vector<std::string>>
    appIdsByWorkspace(const std::string& outputName) const;
    [[nodiscard]] std::vector<WorkspaceWindow> workspaceWindows(const std::string& outputName) const;

    [[nodiscard]] std::optional<std::int64_t> outputId(const std::string& outputName) const;
    [[nodiscard]] std::optional<std::string> firstOutputName() const;
    // Coordenadas (x, y) do espaço de nome "1".."N" na saída; nullopt se não existe.
    [[nodiscard]] std::optional<std::pair<std::uint32_t, std::uint32_t>>
    coordinatesOf(const std::string& outputName, const std::string& workspaceName) const;
    [[nodiscard]] bool empty() const noexcept { return m_outputs.empty(); }

    // Eventos do "watch" que podem mudar grade, espaço atual ou janelas por espaço.
    [[nodiscard]] static bool isRelevantEvent(std::string_view eventName);
    // view-geometry-changed dispara a cada quadro de um arrasto; só vale reler se a janela trocou de espaço.
    // Os demais eventos relevantes devolvem true.
    [[nodiscard]] bool eventChangesPlacement(const nlohmann::json& event) const;

  private:
    struct Output {
      std::int64_t id = 0;
      std::string name;
      std::int32_t width = 0;
      std::int32_t height = 0;
      std::uint32_t gridWidth = 1;
      std::uint32_t gridHeight = 1;
      std::uint32_t currentX = 0;
      std::uint32_t currentY = 0;
    };

    struct View {
      std::int64_t id = 0;
      std::string appId;
      std::string title;
      std::string outputName;
      std::int32_t x = 0;
      std::int32_t y = 0;
      std::int32_t width = 0;
      std::int32_t height = 0;
      bool minimized = false;
      bool sticky = false;
      std::uint32_t workspaceX = 0;
      std::uint32_t workspaceY = 0;
    };

    [[nodiscard]] const Output* findOutput(const std::string& name) const;
    [[nodiscard]] static std::string workspaceName(const Output& output, std::uint32_t x, std::uint32_t y);
    // Mesma conta do Wayfire (workspace-impl.cpp, get_view_main_workspace): a geometria da janela é relativa ao
    // espaço atual, então o espaço dela é o atual mais o deslocamento do centro, limitado à grade.
    static void place(const Output& output, View& view);
    void replaceOutputWorkspaces(std::vector<Workspace>& into, const Output& output) const;

    std::vector<Output> m_outputs;
    std::vector<View> m_views;
  };

} // namespace compositors::wayfire
