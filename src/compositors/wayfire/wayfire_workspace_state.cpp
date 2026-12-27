#include "compositors/wayfire/wayfire_workspace_state.h"

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <unordered_set>

namespace compositors::wayfire {

  namespace {

    std::string stringField(const nlohmann::json& object, const char* key) {
      const auto it = object.find(key);
      return it != object.end() && it->is_string() ? it->get<std::string>() : std::string{};
    }

    std::int64_t intField(const nlohmann::json& object, const char* key, std::int64_t fallback = 0) {
      const auto it = object.find(key);
      return it != object.end() && it->is_number_integer() ? it->get<std::int64_t>() : fallback;
    }

    bool boolField(const nlohmann::json& object, const char* key) {
      const auto it = object.find(key);
      return it != object.end() && it->is_boolean() && it->get<bool>();
    }

    std::uint32_t unsignedField(const nlohmann::json& object, const char* key, std::uint32_t fallback) {
      const std::int64_t value = intField(object, key, -1);
      return value >= 0 ? static_cast<std::uint32_t>(value) : fallback;
    }

  } // namespace

  bool WayfireWorkspaceState::applyOutputs(const nlohmann::json& outputs) {
    if (!outputs.is_array()) {
      return false;
    }
    std::vector<Output> parsed;
    for (const auto& item : outputs) {
      if (!item.is_object()) {
        continue;
      }
      Output out;
      out.id = intField(item, "id", -1);
      out.name = stringField(item, "name");
      if (out.id < 0 || out.name.empty()) {
        continue;
      }
      if (const auto geometry = item.find("geometry"); geometry != item.end() && geometry->is_object()) {
        out.width = static_cast<std::int32_t>(intField(*geometry, "width"));
        out.height = static_cast<std::int32_t>(intField(*geometry, "height"));
      }
      if (const auto ws = item.find("workspace"); ws != item.end() && ws->is_object()) {
        out.gridWidth = std::max<std::uint32_t>(1, unsignedField(*ws, "grid_width", 1));
        out.gridHeight = std::max<std::uint32_t>(1, unsignedField(*ws, "grid_height", 1));
        out.currentX = std::min(unsignedField(*ws, "x", 0), out.gridWidth - 1);
        out.currentY = std::min(unsignedField(*ws, "y", 0), out.gridHeight - 1);
      }
      parsed.push_back(std::move(out));
    }
    m_outputs = std::move(parsed);
    for (auto& view : m_views) {
      if (const Output* out = findOutput(view.outputName); out != nullptr) {
        place(*out, view);
      }
    }
    return true;
  }

  bool WayfireWorkspaceState::applyViews(const nlohmann::json& views) {
    if (!views.is_array()) {
      return false;
    }
    std::vector<View> parsed;
    for (const auto& item : views) {
      if (!item.is_object()) {
        continue;
      }
      // Painéis, fundo e a própria casca vêm como "desktop-environment": não são janelas de trabalho.
      if (stringField(item, "type") != "toplevel" || !boolField(item, "mapped")) {
        continue;
      }
      View view;
      view.id = intField(item, "id", -1);
      view.appId = stringField(item, "app-id");
      view.title = stringField(item, "title");
      view.outputName = stringField(item, "output-name");
      view.minimized = boolField(item, "minimized");
      view.sticky = boolField(item, "sticky");
      if (const auto geometry = item.find("geometry"); geometry != item.end() && geometry->is_object()) {
        view.x = static_cast<std::int32_t>(intField(*geometry, "x"));
        view.y = static_cast<std::int32_t>(intField(*geometry, "y"));
        view.width = static_cast<std::int32_t>(intField(*geometry, "width"));
        view.height = static_cast<std::int32_t>(intField(*geometry, "height"));
      }
      if (view.id < 0 || view.outputName.empty()) {
        continue;
      }
      if (const Output* out = findOutput(view.outputName); out != nullptr) {
        place(*out, view);
      }
      parsed.push_back(std::move(view));
    }
    m_views = std::move(parsed);
    return true;
  }

  const WayfireWorkspaceState::Output* WayfireWorkspaceState::findOutput(const std::string& name) const {
    const auto it = std::ranges::find(m_outputs, name, &Output::name);
    return it != m_outputs.end() ? &*it : nullptr;
  }

  std::string WayfireWorkspaceState::workspaceName(const Output& output, std::uint32_t x, std::uint32_t y) {
    return std::to_string((static_cast<std::uint64_t>(y) * output.gridWidth) + x + 1);
  }

  void WayfireWorkspaceState::place(const Output& output, View& view) {
    auto cell = [](std::int32_t origin, std::int32_t extent, std::int32_t outputExtent, std::uint32_t current,
                   std::uint32_t gridSize) {
      if (outputExtent <= 0) {
        return current;
      }
      const double center = origin + (extent / 2.0);
      const auto offset = static_cast<std::int64_t>(std::floor(center / outputExtent));
      const std::int64_t target = static_cast<std::int64_t>(current) + offset;
      return static_cast<std::uint32_t>(std::clamp<std::int64_t>(target, 0, static_cast<std::int64_t>(gridSize) - 1));
    };
    view.workspaceX = cell(view.x, view.width, output.width, output.currentX, output.gridWidth);
    view.workspaceY = cell(view.y, view.height, output.height, output.currentY, output.gridHeight);
  }

  void WayfireWorkspaceState::replaceOutputWorkspaces(std::vector<Workspace>& into, const Output& output) const {
    std::unordered_set<std::string> occupied;
    for (const auto& view : m_views) {
      if (view.outputName == output.name && !view.sticky) {
        occupied.insert(workspaceName(output, view.workspaceX, view.workspaceY));
      }
    }
    std::uint32_t index = 0;
    for (std::uint32_t y = 0; y < output.gridHeight; ++y) {
      for (std::uint32_t x = 0; x < output.gridWidth; ++x, ++index) {
        const std::string name = workspaceName(output, x, y);
        into.push_back(
            Workspace{
                .id = name,
                .name = name,
                .coordinates = {x, y},
                .index = index,
                .active = x == output.currentX && y == output.currentY,
                .urgent = false,
                .occupied = occupied.contains(name),
            }
        );
      }
    }
  }

  std::vector<Workspace> WayfireWorkspaceState::all() const {
    std::vector<Workspace> result;
    for (const auto& output : m_outputs) {
      replaceOutputWorkspaces(result, output);
    }
    return result;
  }

  std::vector<Workspace> WayfireWorkspaceState::forOutput(const std::string& outputName) const {
    std::vector<Workspace> result;
    if (const Output* output = findOutput(outputName); output != nullptr) {
      replaceOutputWorkspaces(result, *output);
    }
    return result;
  }

  std::unordered_map<std::string, std::vector<std::string>>
  WayfireWorkspaceState::appIdsByWorkspace(const std::string& outputName) const {
    std::unordered_map<std::string, std::vector<std::string>> result;
    for (const auto& output : m_outputs) {
      if (!outputName.empty() && output.name != outputName) {
        continue;
      }
      for (const auto& view : m_views) {
        if (view.outputName != output.name || view.sticky || view.appId.empty()) {
          continue;
        }
        auto& apps = result[workspaceName(output, view.workspaceX, view.workspaceY)];
        if (!std::ranges::contains(apps, view.appId)) {
          apps.push_back(view.appId);
        }
      }
    }
    return result;
  }

  std::vector<WorkspaceWindow> WayfireWorkspaceState::workspaceWindows(const std::string& outputName) const {
    std::vector<WorkspaceWindow> result;
    for (const auto& output : m_outputs) {
      if (!outputName.empty() && output.name != outputName) {
        continue;
      }
      for (const auto& view : m_views) {
        if (view.outputName != output.name || view.sticky) {
          continue;
        }
        result.push_back(
            WorkspaceWindow{
                .windowId = std::to_string(view.id),
                .workspaceKey = workspaceName(output, view.workspaceX, view.workspaceY),
                .appId = view.appId,
                .title = view.title,
                .x = view.x,
                .y = view.y,
                .width = view.width,
                .height = view.height,
                .outputName = output.name,
            }
        );
      }
    }
    return result;
  }

  std::optional<std::int64_t> WayfireWorkspaceState::outputId(const std::string& outputName) const {
    const Output* output = findOutput(outputName);
    return output != nullptr ? std::optional<std::int64_t>(output->id) : std::nullopt;
  }

  std::optional<std::string> WayfireWorkspaceState::firstOutputName() const {
    return m_outputs.empty() ? std::nullopt : std::optional<std::string>(m_outputs.front().name);
  }

  std::optional<std::pair<std::uint32_t, std::uint32_t>>
  WayfireWorkspaceState::coordinatesOf(const std::string& outputName, const std::string& workspaceName) const {
    const Output* output = findOutput(outputName);
    if (output == nullptr || workspaceName.empty()
        || !std::ranges::all_of(workspaceName, [](unsigned char c) { return c >= '0' && c <= '9'; })
        || workspaceName.size() > 6) {
      return std::nullopt;
    }
    const std::uint64_t number = std::stoull(workspaceName);
    const std::uint64_t cells = static_cast<std::uint64_t>(output->gridWidth) * output->gridHeight;
    if (number < 1 || number > cells) {
      return std::nullopt;
    }
    const std::uint64_t index = number - 1;
    return std::pair<std::uint32_t, std::uint32_t>{
        static_cast<std::uint32_t>(index % output->gridWidth), static_cast<std::uint32_t>(index / output->gridWidth)
    };
  }

  bool WayfireWorkspaceState::isRelevantEvent(std::string_view eventName) {
    static constexpr std::string_view kEvents[] = {
        "wset-workspace-changed", "output-wset-changed", "view-mapped",   "view-unmapped",
        "view-workspace-changed", "view-wset-changed",   "view-set-output", "view-sticky",
        "view-geometry-changed",  "output-added",        "output-removed",
    };
    return std::ranges::contains(kEvents, eventName);
  }

  bool WayfireWorkspaceState::eventChangesPlacement(const nlohmann::json& event) const {
    if (!event.is_object() || stringField(event, "event") != "view-geometry-changed") {
      return true;
    }
    const auto viewIt = event.find("view");
    if (viewIt == event.end() || !viewIt->is_object() || stringField(*viewIt, "type") != "toplevel") {
      return false;
    }
    const std::int64_t id = intField(*viewIt, "id", -1);
    const auto known = std::ranges::find(m_views, id, &View::id);
    if (known == m_views.end()) {
      return true;
    }
    const Output* output = findOutput(stringField(*viewIt, "output-name"));
    if (output == nullptr || output->name != known->outputName) {
      return true;
    }
    View probe = *known;
    if (const auto geometry = viewIt->find("geometry"); geometry != viewIt->end() && geometry->is_object()) {
      probe.x = static_cast<std::int32_t>(intField(*geometry, "x"));
      probe.y = static_cast<std::int32_t>(intField(*geometry, "y"));
      probe.width = static_cast<std::int32_t>(intField(*geometry, "width"));
      probe.height = static_cast<std::int32_t>(intField(*geometry, "height"));
    }
    place(*output, probe);
    return probe.workspaceX != known->workspaceX || probe.workspaceY != known->workspaceY;
  }

} // namespace compositors::wayfire
