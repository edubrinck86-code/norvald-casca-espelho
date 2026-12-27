#pragma once

#include "shell/control_center/tab.h"
#include "shell/norvald/ilha_pecas.h"

#include <cstdint>
#include <string>
#include <vector>

class Flex;
class Glyph;
class Label;
class ProgressBar;
class Renderer;
class Segmented;
class Toggle;
class UPowerService;
class PowerProfilesService;
class PowerTabTestAccess;
struct UPowerChargeLimitState;

class ConfigService;
class IdleInhibitor;

class PowerTab : public Tab {
public:
  PowerTab(
      UPowerService* upower, PowerProfilesService* powerProfiles, ConfigService* config = nullptr,
      IdleInhibitor* idle = nullptr
  );

  std::unique_ptr<Flex> create() override;
  void onClose() override;

private:
  friend class PowerTabTestAccess;

  enum class ChargeLimitMode : std::uint8_t {
    Unsupported,
    UPowerActive,
    UPowerDisabled,
    ExternallyManaged,
    FirmwareManaged,
    ReadOnly,
  };

  struct ChargeLimitControlState {
    bool visible = false;
    bool checked = false;
    bool enabled = false;

    bool operator==(const ChargeLimitControlState&) const = default;
  };

  static ChargeLimitMode classifyChargeLimit(const UPowerChargeLimitState& state) noexcept;
  static ChargeLimitControlState chargeLimitControlState(const UPowerChargeLimitState& state) noexcept;
  static bool shouldShowChargeLimit(const UPowerChargeLimitState& state) noexcept;

  void doLayout(Renderer& renderer, float contentWidth, float bodyHeight) override;
  void doUpdate(Renderer& renderer) override;

  void buildStatusCard(Flex& root, float scale);
  void buildChargingCard(Flex& root, float scale);
  void buildProfilesCard(Flex& root, float scale);
  void buildRestCard(Flex& root, float scale);
  void buildPeripheralsCard(Flex& root, float scale);

  void syncBatteryStatus();
  void rebuildChargeLimits();
  void syncPowerProfiles();
  void syncBatteryHealth();
  void syncRest();
  void rebuildPeripherals();

  UPowerService* m_upower = nullptr;
  PowerProfilesService* m_powerProfiles = nullptr;
  ConfigService* m_config = nullptr;
  IdleInhibitor* m_idle = nullptr;

  Flex* m_root = nullptr;
  Flex* m_colBateria = nullptr;
  Flex* m_colPerfil = nullptr;
  Flex* m_colDescanso = nullptr;

  // Battery status
  Flex* m_statusCard = nullptr;
  Glyph* m_statusGlyph = nullptr;
  Label* m_percentLabel = nullptr;
  Label* m_stateLabel = nullptr;
  ProgressBar* m_levelBar = nullptr;
  Flex* m_timeRow = nullptr;
  Label* m_timeLabel = nullptr;
  Flex* m_rateRow = nullptr;
  Label* m_rateLabel = nullptr;

  // Battery charging limits
  Flex* m_chargingCard = nullptr;
  Flex* m_chargingList = nullptr;
  struct ChargeLimitRow {
    Flex* row = nullptr;
    Label* nameLabel = nullptr;
    Label* behaviorLabel = nullptr;
    Label* configuredLabel = nullptr;
    Label* managementLabel = nullptr;
    Label* errorLabel = nullptr;
    Flex* controlRow = nullptr;
    Label* controlLabel = nullptr;
    Toggle* toggle = nullptr;
  };
  std::vector<ChargeLimitRow> m_chargeLimitRows;
  std::string m_lastChargeLimitKey;

  // Power profiles
  Flex* m_profilesCard = nullptr;
  Label* m_perfilAtivo = nullptr;
  std::vector<norvald::ilha::Linha> m_perfis;
  Flex* m_inhibitedRow = nullptr;
  Label* m_inhibitedLabel = nullptr;
  std::vector<std::string> m_profileOrder;

  // Battery health
  Flex* m_healthCard = nullptr;
  Label* m_healthLabel = nullptr;

  // Rest: what the idle behaviours will do, and the switch that holds them back
  norvald::ilha::Cabeca m_descanso;
  norvald::ilha::Linha m_suspender;
  Toggle* m_cafeina = nullptr;

  // Peripheral batteries
  Flex* m_peripheralsCard = nullptr;
  Flex* m_peripheralsList = nullptr;

  struct PeripheralRow {
    std::string path;
    Flex* row = nullptr;
    Label* nameLabel = nullptr;
    Label* pctLabel = nullptr;
    ProgressBar* bar = nullptr;
  };
  std::vector<PeripheralRow> m_peripheralRows;
  std::string m_lastPeripheralKey;
};
