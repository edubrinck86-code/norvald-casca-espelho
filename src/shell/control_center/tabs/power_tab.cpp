#include "shell/control_center/tabs/power_tab.h"

#include "config/config_service.h"
#include "dbus/power/power_profiles_service.h"
#include "dbus/upower/upower_service.h"
#include "i18n/i18n.h"
#include "idle/idle_inhibitor.h"
#include "render/core/renderer.h"
#include "shell/norvald/ilha_pecas.h"
#include "shell/panel/panel_manager.h"
#include "time/time_format.h"
#include "ui/builders.h"
#include "ui/controls/toggle.h"
#include "ui/norvald_estilo.h"
#include "ui/palette.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <string>

using namespace control_center;
namespace ilha = norvald::ilha;

namespace {


  std::string deviceDisplayName(const UPowerDeviceInfo& info) {
    if (!info.model.empty()) {
      return info.model;
    }
    if (!info.vendor.empty()) {
      return info.vendor;
    }
    return i18n::tr("control-center.power.unknown-device");
  }

  std::string thresholdBehavior(const std::optional<std::uint32_t>& start, const std::optional<std::uint32_t>& end) {
    if (start.has_value() && end.has_value()) {
      return i18n::tr(
          "control-center.power.charging.starts-stops", "start", std::to_string(*start), "end", std::to_string(*end)
      );
    }
    if (start.has_value()) {
      return i18n::tr("control-center.power.charging.starts", "start", std::to_string(*start));
    }
    if (end.has_value()) {
      return i18n::tr("control-center.power.charging.stops", "end", std::to_string(*end));
    }
    return {};
  }

  bool sameThresholds(const UPowerChargeLimitState& state) {
    return state.configuredStart == state.effectiveStart && state.configuredEnd == state.effectiveEnd;
  }

} // namespace

PowerTab::ChargeLimitMode PowerTab::classifyChargeLimit(const UPowerChargeLimitState& state) noexcept {
  if (!state.requestPending && state.enabledAvailable && !state.enabled && state.hasRestrictiveThreshold()) {
    return ChargeLimitMode::ExternallyManaged;
  }

  const bool firmware = state.supportedSettings.has_value() && ((*state.supportedSettings & 4U) != 0U);
  const bool hasNumericThreshold = state.configuredStart.has_value()
      || state.configuredEnd.has_value()
      || state.effectiveStart.has_value()
      || state.effectiveEnd.has_value();
  const bool controllable = state.supported && state.methodAvailable && state.enabledAvailable;
  if (controllable) {
    if (!state.enabled) {
      return ChargeLimitMode::UPowerDisabled;
    }
    return firmware && !hasNumericThreshold ? ChargeLimitMode::FirmwareManaged : ChargeLimitMode::UPowerActive;
  }

  if (state.supported && firmware && !hasNumericThreshold) {
    return ChargeLimitMode::FirmwareManaged;
  }
  if (state.supported || hasNumericThreshold) {
    return ChargeLimitMode::ReadOnly;
  }
  return ChargeLimitMode::Unsupported;
}

PowerTab::ChargeLimitControlState PowerTab::chargeLimitControlState(const UPowerChargeLimitState& state) noexcept {
  const ChargeLimitMode mode = classifyChargeLimit(state);
  ChargeLimitControlState control;
  const bool controllable = state.supported && state.methodAvailable && state.enabledAvailable;
  control.visible = mode == ChargeLimitMode::ExternallyManaged
      || (controllable
          && (mode == ChargeLimitMode::UPowerActive
              || mode == ChargeLimitMode::UPowerDisabled
              || mode == ChargeLimitMode::FirmwareManaged));
  control.checked = mode == ChargeLimitMode::ExternallyManaged ? true : state.requestedEnabled.value_or(state.enabled);
  control.enabled = control.visible && mode != ChargeLimitMode::ExternallyManaged && !state.requestPending;
  return control;
}

bool PowerTab::shouldShowChargeLimit(const UPowerChargeLimitState& state) noexcept {
  const bool hasNumericThreshold = state.configuredStart.has_value()
      || state.configuredEnd.has_value()
      || state.effectiveStart.has_value()
      || state.effectiveEnd.has_value();
  const bool firmwareManaged = state.supportedSettings.has_value() && ((*state.supportedSettings & 4U) != 0U);
  return hasNumericThreshold || firmwareManaged || chargeLimitControlState(state).visible;
}

PowerTab::PowerTab(
    UPowerService* upower, PowerProfilesService* powerProfiles, ConfigService* config, IdleInhibitor* idle
)
    : m_upower(upower), m_powerProfiles(powerProfiles), m_config(config), m_idle(idle) {}

std::unique_ptr<Flex> PowerTab::create() {
  const float scale = contentScale();

  // Norvald: três colunas no lugar da fila que rolava: a bateria e os acessórios, o desempenho e o descanso.
  auto tab = ui::row(
      {.out = &m_root, .align = FlexAlign::Stretch, .gap = ilha::kVao * scale}, ilha::novaColuna(scale, &m_colBateria),
      ilha::novaColuna(scale, &m_colPerfil), ilha::novaColuna(scale, &m_colDescanso)
  );
  for (Flex* c : {m_colBateria, m_colPerfil, m_colDescanso}) {
    c->setGap(26.0F * scale);
  }
  buildStatusCard(*m_colBateria, scale);
  buildPeripheralsCard(*m_colBateria, scale);
  buildProfilesCard(*m_colPerfil, scale);
  buildChargingCard(*m_colBateria, scale);
  buildRestCard(*m_colDescanso, scale);
  m_colDescanso->addChild(ui::column({.flexGrow = 1.0F}));
  m_colDescanso->addChild(ui::button({
      .text = "Bloquear, suspender ou desligar",
      .glyph = "shutdown",
      .fontSize = 13.0F * scale,
      .glyphSize = 17.0F * scale,
      .minHeight = 44.0F * scale,
      .gap = 9.0F * scale,
      .onClick = [] { PanelManager::instance().togglePanel("session"); },
  }));

  return tab;
}

void PowerTab::buildChargingCard(Flex& root, float scale) {
  if (m_upower == nullptr) {
    return;
  }

  auto card = ui::column({
      .visible = false,
      .configure = [scale](Flex& section) { ilha::bloco(section, scale); },
  });
  m_chargingCard = card.get();
  card->addChild(makeCardHeaderRow(i18n::tr("control-center.power.charging.title"), scale));
  card->addChild(
      ui::column({
          .out = &m_chargingList,
          .align = FlexAlign::Stretch,
          .gap = Style::spaceMd * scale,
      })
  );
  root.addChild(std::move(card));
}

void PowerTab::buildStatusCard(Flex& root, float scale) {
  if (m_upower == nullptr) {
    return;
  }

  auto card = ui::column({
      .configure = [scale](Flex& section) { ilha::bloco(section, scale); },
  });
  m_statusCard = card.get();

  ilha::Cabeca topo;
  card->addChild(ilha::cabeca(topo, i18n::tr("control-center.power.battery"), scale, ilha::kGrande));
  ilha::dizer(topo, "--", " ");
  m_percentLabel = topo.grande;
  m_stateLabel = topo.sub;
  auto saude = ilha::etiqueta("", scale, &m_healthLabel);
  saude->setVisible(false);
  m_healthCard = saude.get();
  topo.topo->addChild(std::move(saude));
  topo.topo->addChild(ui::glyph({
      .out = &m_statusGlyph,
      .glyph = batteryGlyphName(0.0, BatteryState::Unknown),
      .glyphSize = 20.0F * scale,
      .color = norvald::estilo::tintaCalma(),
  }));

  card->addChild(
      ui::progressBar({
          .out = &m_levelBar,
          .fill = colorSpecFromRole(ColorRole::Primary),
          .track = colorSpecFromRole(ColorRole::Surface),
          .radius = 3.0F * scale,
          .progress = 0.0F,
          .height = 6.0F * scale,
      })
  );

  auto timeRow = ui::row(
      {.out = &m_timeRow, .align = FlexAlign::Center, .gap = Style::spaceXs * scale, .visible = false},
      ui::glyph({
          .glyph = "clock",
          .glyphSize = Style::fontSizeCaption * scale,
          .color = colorSpecFromRole(ColorRole::OnSurfaceVariant),
      }),
      ui::label({
          .out = &m_timeLabel,
          .text = "",
          .fontSize = Style::fontSizeCaption * scale,
          .color = colorSpecFromRole(ColorRole::OnSurfaceVariant),
      })
  );
  card->addChild(std::move(timeRow));

  auto rateRow = ui::row(
      {.out = &m_rateRow, .align = FlexAlign::Center, .gap = Style::spaceXs * scale, .visible = false},
      ui::glyph({
          .glyph = "bolt",
          .glyphSize = Style::fontSizeCaption * scale,
          .color = colorSpecFromRole(ColorRole::OnSurfaceVariant),
      }),
      ui::label({
          .out = &m_rateLabel,
          .text = "",
          .fontSize = Style::fontSizeCaption * scale,
          .color = colorSpecFromRole(ColorRole::OnSurfaceVariant),
      })
  );
  card->addChild(std::move(rateRow));

  root.addChild(std::move(card));
}

void PowerTab::buildProfilesCard(Flex& root, float scale) {
  if (m_powerProfiles == nullptr) {
    return;
  }

  m_profileOrder.clear();
  const auto& available = m_powerProfiles->profiles();
  for (const auto& candidate : powerProfileOrder()) {
    if (std::ranges::find(available, candidate) != available.end()) {
      m_profileOrder.emplace_back(candidate);
    }
  }
  if (m_profileOrder.empty()) {
    return;
  }

  auto card = ui::column({
      .configure = [scale](Flex& section) { ilha::bloco(section, scale); },
  });
  m_profilesCard = card.get();

  ilha::Cabeca topo;
  card->addChild(ilha::cabeca(topo, i18n::tr("control-center.power.power-profile"), scale));
  ilha::dizer(topo, " ", "Quanto o Mac acelera quando precisa");
  m_perfilAtivo = topo.grande;
  card->addChild(ilha::vao(4.0F * scale));
  m_perfis.assign(m_profileOrder.size(), {});
  for (std::size_t i = 0; i < m_profileOrder.size(); ++i) {
    card->addChild(ilha::linha(
        m_perfis[i], profileGlyphName(m_profileOrder[i]), profileLabel(m_profileOrder[i]),
        m_profileOrder[i] == "power-saver"       ? "Mais frio e silencioso"
            : m_profileOrder[i] == "performance" ? "Mais rápido e mais quente"
                                                 : "Para o dia todo",
        scale,
        [this, i] {
          if (m_powerProfiles != nullptr) {
            (void)m_powerProfiles->setActiveProfile(m_profileOrder[i]);
          }
        }
    ));
  }

  auto inhibitedRow = ui::row(
      {.out = &m_inhibitedRow, .align = FlexAlign::Center, .gap = Style::spaceXs * scale, .visible = false},
      ui::glyph({
          .glyph = "alert-triangle",
          .glyphSize = Style::fontSizeCaption * scale,
          .color = colorSpecFromRole(ColorRole::Error),
      }),
      ui::label({
          .out = &m_inhibitedLabel,
          .text = i18n::tr("control-center.power.performance-inhibited"),
          .fontSize = Style::fontSizeCaption * scale,
          .color = colorSpecFromRole(ColorRole::OnSurfaceVariant),
          .flexGrow = 1.0F,
      })
  );
  card->addChild(std::move(inhibitedRow));

  root.addChild(std::move(card));
}

void PowerTab::buildRestCard(Flex& root, float scale) {
  root.setGap(12.0F * scale);
  root.addChild(ilha::cabeca(m_descanso, "Descanso", scale, ilha::kGrande));
  ilha::dizer(m_descanso, "--", " ");
  root.addChild(ilha::vao(2.0F * scale));

  ilha::Linha l;
  auto cafe = ilha::fila(l, "caffeine-on", "Cafeína", "Mantém a tela acesa", scale);
  cafe->addChild(ui::toggle({
      .out = &m_cafeina,
      .scale = scale,
      .onChange =
          [this](bool liga) {
            if (m_idle != nullptr) {
              m_idle->setEnabled(liga);
            }
          },
  }));
  root.addChild(std::move(cafe));
  auto suspender = ilha::linha(m_suspender, "nightlight-on", "Suspender sozinho", " ", scale, [] {
    PanelManager::instance().openSettingsWindow();
  });
  suspender->setTooltip("Mudar nas Configurações");
  root.addChild(std::move(suspender));
}

void PowerTab::buildPeripheralsCard(Flex& root, float scale) {
  if (m_upower == nullptr) {
    return;
  }

  auto card = ui::column({
      .visible = false,
      .configure = [scale](Flex& section) { ilha::bloco(section, scale); },
  });
  m_peripheralsCard = card.get();

  card->addChild(makeCardHeaderRow(i18n::tr("control-center.power.peripherals"), scale));

  auto list = ui::column({.out = &m_peripheralsList, .align = FlexAlign::Stretch, .gap = 12.0F * scale});
  card->addChild(std::move(list));

  root.addChild(std::move(card));
}

void PowerTab::onClose() {
  m_root = m_colBateria = m_colPerfil = m_colDescanso = nullptr;
  m_perfilAtivo = nullptr;
  m_perfis.clear();
  m_statusCard = nullptr;
  m_statusGlyph = nullptr;
  m_percentLabel = nullptr;
  m_stateLabel = nullptr;
  m_levelBar = nullptr;
  m_timeRow = nullptr;
  m_timeLabel = nullptr;
  m_rateRow = nullptr;
  m_rateLabel = nullptr;
  m_chargingCard = nullptr;
  m_chargingList = nullptr;
  m_chargeLimitRows.clear();
  m_lastChargeLimitKey.clear();
  m_profilesCard = nullptr;
  m_inhibitedRow = nullptr;
  m_inhibitedLabel = nullptr;
  m_healthCard = nullptr;
  m_healthLabel = nullptr;
  m_descanso = {};
  m_suspender = {};
  m_cafeina = nullptr;
  m_peripheralsCard = nullptr;
  m_peripheralsList = nullptr;
  m_peripheralRows.clear();
  m_lastPeripheralKey.clear();
}

void PowerTab::doLayout(Renderer& renderer, float contentWidth, float bodyHeight) {
  if (m_root == nullptr) {
    return;
  }
  rebuildPeripherals();
  rebuildChargeLimits();
  m_colPerfil->setVisible(m_profilesCard != nullptr);
  ilha::repartir({{m_colBateria, 1.15F}, {m_colPerfil, 1.0F}, {m_colDescanso, 1.0F}}, contentWidth, contentScale());
  m_root->setSize(contentWidth, bodyHeight);
  m_root->layout(renderer);
}

void PowerTab::doUpdate(Renderer& /*renderer*/) {
  syncBatteryStatus();
  rebuildChargeLimits();
  syncPowerProfiles();
  syncBatteryHealth();
  syncRest();
  rebuildPeripherals();
}

void PowerTab::rebuildChargeLimits() {
  if (m_chargingCard == nullptr || m_chargingList == nullptr || m_upower == nullptr) {
    return;
  }

  std::vector<UPowerDeviceInfo> batteries;
  for (auto& device : m_upower->batteryDevices()) {
    if (device.isLaptopBattery() && device.isPresent && shouldShowChargeLimit(device.chargeLimit)) {
      batteries.push_back(std::move(device));
    }
  }

  std::string key = std::to_string(batteries.size()) + ':';
  for (const auto& battery : batteries) {
    key += battery.path;
    key += ';';
  }

  if (key != m_lastChargeLimitKey) {
    m_lastChargeLimitKey = key;
    for (auto& entry : m_chargeLimitRows) {
      if (entry.row != nullptr) {
        m_chargingList->removeChild(entry.row);
      }
    }
    m_chargeLimitRows.clear();

    const float scale = contentScale();
    const bool showNames = batteries.size() > 1;
    for (const auto& battery : batteries) {
      ChargeLimitRow entry;
      auto row = ui::column({
          .out = &entry.row,
          .align = FlexAlign::Stretch,
          .gap = Style::spaceXs * scale,
      });
      row->addChild(
          ui::label({
              .out = &entry.nameLabel,
              .text = deviceDisplayName(battery),
              .fontSize = Style::fontSizeBody * scale,
              .fontWeight = FontWeight::Bold,
              .color = colorSpecFromRole(ColorRole::OnSurface),
              .maxLines = 1,
              .ellipsize = TextEllipsize::End,
              .visible = showNames,
          })
      );
      row->addChild(
          ui::label({
              .out = &entry.behaviorLabel,
              .text = "",
              .fontSize = Style::fontSizeCaption * scale,
              .color = colorSpecFromRole(ColorRole::OnSurface),
          })
      );
      row->addChild(
          ui::label({
              .out = &entry.configuredLabel,
              .text = "",
              .fontSize = Style::fontSizeCaption * scale,
              .color = colorSpecFromRole(ColorRole::OnSurfaceVariant),
              .visible = false,
          })
      );
      row->addChild(
          ui::row(
              {.out = &entry.controlRow, .align = FlexAlign::Center, .gap = Style::spaceSm * scale, .visible = false},
              ui::label({
                  .out = &entry.controlLabel,
                  .text = i18n::tr("control-center.power.charging.use-thresholds"),
                  .fontSize = Style::fontSizeCaption * scale,
                  .color = colorSpecFromRole(ColorRole::OnSurface),
                  .flexGrow = 1.0F,
              }),
              ui::toggle({
                  .out = &entry.toggle,
                  .checkedImmediate = battery.chargeLimit.enabled,
                  .toggleSize = ToggleSize::Small,
                  .scale = scale,
                  .onChange = [this, path = battery.path](bool checked) {
                    if (m_upower != nullptr) {
                      (void)m_upower->enableChargeThreshold(path, checked);
                    }
                  },
              })
          )
      );
      row->addChild(
          ui::label({
              .out = &entry.managementLabel,
              .text = "",
              .fontSize = Style::fontSizeCaption * scale,
              .color = colorSpecFromRole(ColorRole::OnSurfaceVariant),
              .visible = false,
          })
      );
      row->addChild(
          ui::label({
              .out = &entry.errorLabel,
              .text = "",
              .fontSize = Style::fontSizeCaption * scale,
              .color = colorSpecFromRole(ColorRole::Error),
              .visible = false,
          })
      );
      m_chargingList->addChild(std::move(row));
      m_chargeLimitRows.push_back(entry);
    }
  }

  m_chargingCard->setVisible(!batteries.empty());
  for (std::size_t i = 0; i < batteries.size() && i < m_chargeLimitRows.size(); ++i) {
    const auto& state = batteries[i].chargeLimit;
    auto& row = m_chargeLimitRows[i];
    const ChargeLimitMode mode = classifyChargeLimit(state);
    const bool permitsFullCharge = (state.enabledAvailable && !state.enabled && !state.hasRestrictiveThreshold())
        || (state.effectiveEnd == 100U && (!state.effectiveStart.has_value() || state.effectiveStart == 0U));
    if (row.nameLabel != nullptr) {
      row.nameLabel->setText(deviceDisplayName(batteries[i]));
    }
    const ChargeLimitControlState control = chargeLimitControlState(state);
    const std::string effective = thresholdBehavior(state.effectiveStart, state.effectiveEnd);
    const std::string configured = thresholdBehavior(state.configuredStart, state.configuredEnd);
    const bool presentConfiguredAsPrimary =
        control.visible && mode != ChargeLimitMode::ExternallyManaged && control.checked && !configured.empty();
    std::string behavior = control.visible && mode != ChargeLimitMode::ExternallyManaged && !control.checked
        ? i18n::tr("control-center.power.charging.full-charge")
        : (presentConfiguredAsPrimary
               ? configured
               : (permitsFullCharge ? i18n::tr("control-center.power.charging.full-charge") : effective));
    if (behavior.empty()) {
      if (mode == ChargeLimitMode::FirmwareManaged) {
        behavior = i18n::tr("control-center.power.charging.firmware-managed");
      } else {
        behavior = i18n::tr("control-center.power.charging.unreadable");
      }
    }
    row.behaviorLabel->setText(behavior);
    row.behaviorLabel->setColor(colorSpecFromRole(ColorRole::OnSurface));

    const bool showConfigured = (mode == ChargeLimitMode::ExternallyManaged || !control.visible)
        && !configured.empty()
        && !sameThresholds(state);
    row.configuredLabel->setVisible(showConfigured);
    if (showConfigured) {
      row.configuredLabel->setText(i18n::tr("control-center.power.charging.configured", "limits", configured));
    }

    std::string management;
    if (mode == ChargeLimitMode::ExternallyManaged) {
      management = i18n::tr("control-center.power.charging.externally-managed");
    } else if (mode == ChargeLimitMode::Unsupported) {
      management = i18n::tr("control-center.power.charging.unsupported");
    } else if (mode == ChargeLimitMode::ReadOnly || (mode == ChargeLimitMode::FirmwareManaged && !control.visible)) {
      management = i18n::tr("control-center.power.charging.display-only");
    }
    row.managementLabel->setVisible(!management.empty());
    if (!management.empty()) {
      row.managementLabel->setText(management);
      row.managementLabel->setColor(
          colorSpecFromRole(ColorRole::OnSurfaceVariant, mode == ChargeLimitMode::ExternallyManaged ? 0.55F : 1.0F)
      );
    }

    row.controlRow->setVisible(control.visible);
    if (control.visible) {
      row.controlLabel->setColor(
          mode == ChargeLimitMode::ExternallyManaged ? colorSpecFromRole(ColorRole::OnSurfaceVariant, 0.55F)
                                                     : colorSpecFromRole(ColorRole::OnSurface)
      );
      row.toggle->setCheckedImmediate(control.checked);
      row.toggle->setEnabled(control.enabled);
    }

    const bool hasError = state.operationError != ChargeLimitOperationError::None;
    row.errorLabel->setVisible(hasError);
    if (hasError) {
      row.errorLabel->setText(
          i18n::tr(
              state.operationError == ChargeLimitOperationError::PermissionDenied
                  ? "control-center.power.charging.error-denied"
                  : "control-center.power.charging.error-failed"
          )
      );
    }
  }
}

void PowerTab::syncBatteryStatus() {
  if (m_statusCard == nullptr || m_upower == nullptr) {
    return;
  }

  // A peripheral backing the default state is already listed under Connected Devices.
  const UPowerState& state = m_upower->state();
  const bool visible = state.isPresent && m_upower->statePeripheralPath().empty();
  m_statusCard->setVisible(visible);
  if (!visible) {
    return;
  }

  if (m_statusGlyph != nullptr) {
    m_statusGlyph->setGlyph(batteryGlyphName(state.percentage, state.state));
  }
  if (m_percentLabel != nullptr) {
    m_percentLabel->setText(std::format("{:.0F}%", state.percentage));
  }
  if (m_stateLabel != nullptr) {
    m_stateLabel->setText(batteryStateLabel(state.state));
  }
  if (m_levelBar != nullptr) {
    m_levelBar->setProgress(static_cast<float>(std::clamp(state.percentage / 100.0, 0.0, 1.0)));
    const bool low = state.state == BatteryState::Discharging && state.percentage <= 20.0;
    m_levelBar->setFill(colorSpecFromRole(low ? ColorRole::Error : ColorRole::Primary));
  }

  const bool charging = state.state == BatteryState::Charging || state.state == BatteryState::PendingCharge;
  const std::int64_t seconds = charging ? state.timeToFull : state.timeToEmpty;
  if (m_timeRow != nullptr) {
    const bool show = seconds > 0;
    m_timeRow->setVisible(show);
    if (show && m_timeLabel != nullptr) {
      const std::string duration = formatDuration(std::chrono::seconds{seconds});
      m_timeLabel->setText(
          i18n::tr(
              charging ? "control-center.power.time-to-full" : "control-center.power.time-to-empty", "time", duration
          )
      );
    }
  }

  if (m_rateRow != nullptr) {
    const bool show = state.energyRate > 0.0;
    m_rateRow->setVisible(show);
    if (show && m_rateLabel != nullptr) {
      m_rateLabel->setText(std::format("{:.1F} W", state.energyRate));
    }
  }
}

void PowerTab::syncPowerProfiles() {
  if (m_perfilAtivo == nullptr || m_powerProfiles == nullptr) {
    return;
  }

  const auto& active = m_powerProfiles->activeProfile();
  for (std::size_t i = 0; i < m_perfis.size(); ++i) {
    ilha::acender(*m_perfis[i].circulo, m_perfis[i].glifo, m_profileOrder[i] == active);
  }
  m_perfilAtivo->setText(profileLabel(active));

  if (m_inhibitedRow != nullptr) {
    m_inhibitedRow->setVisible(!m_powerProfiles->state().performanceInhibited.empty());
  }
}

void PowerTab::syncBatteryHealth() {
  if (m_healthCard == nullptr || m_upower == nullptr) {
    return;
  }

  const UPowerDeviceInfo* battery = m_upower->defaultSystemBattery();
  const std::optional<double> health = battery != nullptr ? battery->healthPercent() : std::nullopt;
  m_healthCard->setVisible(health.has_value());
  if (!health) {
    return;
  }

  if (m_healthLabel != nullptr) {
    m_healthLabel->setText(std::format("Saúde {:.0F}%", *health));
  }
}

void PowerTab::syncRest() {
  if (m_descanso.grande == nullptr) {
    return;
  }
  const auto espera = [this](std::initializer_list<std::string_view> acoes) {
    double menor = 0.0;
    if (m_config != nullptr) {
      for (const auto& b : m_config->config().idle.behaviors) {
        if (b.enabled && b.timeoutSeconds > 0.0 && std::ranges::find(acoes, b.action) != acoes.end()
            && (menor == 0.0 || b.timeoutSeconds < menor)) {
          menor = b.timeoutSeconds;
        }
      }
    }
    return menor;
  };
  const auto tempo = [](double segundos) {
    return segundos < 60.0 ? std::format("{:.0F} s", segundos) : std::format("{:.0F} min", segundos / 60.0);
  };
  const bool acordado = m_idle != nullptr && m_idle->enabled();
  const double tela = espera({"screen_off"});
  const double sono = espera({"suspend", "lock_and_suspend"});
  ilha::dizer(
      m_descanso, acordado ? "Acordado" : tela > 0.0 ? tempo(tela) : "Nunca",
      acordado         ? "A cafeína segura a tela"
          : tela > 0.0 ? "Parado, a tela apaga"
                       : "A tela não apaga sozinha"
  );
  if (m_cafeina != nullptr && m_cafeina->checked() != acordado) {
    m_cafeina->setChecked(acordado);
  }
  m_suspender.detalhe->setText(sono > 0.0 ? "Depois de " + tempo(sono) + " parado" : "Desligado");
  ilha::acender(*m_suspender.circulo, m_suspender.glifo, sono > 0.0);
}

void PowerTab::rebuildPeripherals() {
  if (m_peripheralsCard == nullptr || m_peripheralsList == nullptr || m_upower == nullptr) {
    return;
  }

  std::vector<UPowerDeviceInfo> peripherals;
  for (auto& device : m_upower->batteryDevices()) {
    if (!device.isLaptopBattery() && device.isPresent) {
      peripherals.push_back(std::move(device));
    }
  }

  std::string key;
  for (const auto& device : peripherals) {
    key += device.path;
    key += ';';
  }

  const bool structuralChange = key != m_lastPeripheralKey;
  if (structuralChange) {
    m_lastPeripheralKey = key;

    for (auto& entry : m_peripheralRows) {
      if (entry.row != nullptr) {
        m_peripheralsList->removeChild(entry.row);
      }
    }
    m_peripheralRows.clear();

    const float scale = contentScale();
    for (const auto& device : peripherals) {
      PeripheralRow entry;
      entry.path = device.path;
      ilha::Linha l;
      auto row = ilha::fila(l, batteryDeviceGlyphName(device.type), deviceDisplayName(device), "", scale);
      l.valor->setVisible(true);
      entry.row = l.raiz;
      entry.nameLabel = l.nome;
      entry.pctLabel = l.valor;
      m_peripheralsList->addChild(std::move(row));
      m_peripheralRows.push_back(std::move(entry));
    }
  }

  m_peripheralsCard->setVisible(!peripherals.empty());

  for (std::size_t i = 0; i < m_peripheralRows.size() && i < peripherals.size(); ++i) {
    if (m_peripheralRows[i].pctLabel != nullptr) {
      m_peripheralRows[i].pctLabel->setText(std::format("{:.0F}%", peripherals[i].state.percentage));
    }
  }
}
