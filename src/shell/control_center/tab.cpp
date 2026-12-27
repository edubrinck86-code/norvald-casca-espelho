#include "shell/control_center/tab.h"

#include "shell/norvald/ilha_pecas.h"
#include "ui/builders.h"
#include "ui/controls/collapsible.h"
#include "ui/norvald_estilo.h"
#include "ui/norvald_relevo.h"

#include <memory>
#include <utility>

namespace control_center {

  void applySectionCardStyle(Flex& card, float scale, float fillOpacity) {
    card.setCardStyle(scale, fillOpacity);
    card.setDirection(FlexDirection::Vertical);
    card.setAlign(FlexAlign::Stretch);
    card.setGap(Style::spaceSm * scale);
    card.setPadding(Style::spaceMd * scale);
    if (norvald::relevo::ativo()) {
      norvald::ilha::coluna(card, scale);
      card.setGap(12.0F * scale);
    }
  }

  Label* addTitle(Flex& parent, const std::string& text, float scale) {
    Label* ptr = nullptr;
    auto label = ui::label({
        .out = &ptr,
        .text = text,
        .fontSize = 14.0F * scale,
        .color = norvald::estilo::tintaCalma(),
    });
    parent.addChild(std::move(label));
    return ptr;
  }

  std::unique_ptr<Flex> makeCardHeaderRow(const std::string& title, float scale) {
    return ui::row(
        {.align = FlexAlign::Center, .gap = Style::spaceSm * scale, .minHeight = Style::controlHeightSm * scale},
        ui::label({
            .text = title,
            .fontSize = 14.0F * scale,
            .color = norvald::estilo::tintaCalma(),
            .flexGrow = 1.0F,
        })
    );
  }

  void applyExpandableRowStyle(Collapsible& row, float scale) {
    row.setScale(scale);
    row.setStyleRadius(Style::radiusMd, scale);
    row.setFill(colorSpecFromRole(ColorRole::Surface));
    row.clearBorder();
    if (norvald::relevo::ativo()) {
      norvald::relevo::tecla(row, norvald::ilha::kLinha * 0.5F * scale);
    }
  }

  std::unique_ptr<Flex> makeExpandableRowHeader(float scale) {
    auto header = ui::row(
        {.align = FlexAlign::Center, .gap = Style::spaceSm * scale, .minHeight = Style::controlHeightLg * scale}
    );
    header->setPadding(Style::spaceSm * scale, Style::spaceMd * scale);
    if (norvald::relevo::ativo()) {
      header->setMinHeight(norvald::ilha::kLinha * scale);
      header->setPadding(6.0F * scale, 10.0F * scale, 6.0F * scale, 18.0F * scale);
      header->setGap(12.0F * scale);
    }
    return header;
  }

  std::unique_ptr<Flex> makeExpandableRowBody(float scale) {
    return ui::column({
        .align = FlexAlign::Stretch,
        .gap = Style::spaceSm * scale,
        .configure = [scale](Flex& col) {
          col.setPadding(
              Style::spaceXs * scale, Style::spaceMd * scale, Style::spaceSm * scale, Style::spaceMd * scale
          );
        },
    });
  }

  std::unique_ptr<Flex> makeExpandableRowDetail(const std::string& label, std::unique_ptr<Node> control, float scale) {
    auto row = ui::row(
        {.align = FlexAlign::Center, .gap = Style::spaceSm * scale},
        ui::label({
            .text = label,
            .fontSize = Style::fontSizeCaption * scale,
            .color = colorSpecFromRole(ColorRole::OnSurfaceVariant),
            .flexGrow = 1.0F,
        })
    );
    row->addChild(std::move(control));
    return row;
  }

  std::unique_ptr<Button>
  makeRowActionButton(std::string glyph, ButtonVariant variant, float scale, std::function<void()> onClick) {
    return ui::button({
        .glyph = std::move(glyph),
        .glyphSize = Style::fontSizeBody * scale,
        .variant = variant,
        .minWidth = Style::controlHeightSm * scale,
        .minHeight = Style::controlHeightSm * scale,
        .padding = Style::spaceXs * scale,
        .styleRadius = Style::radiusSm,
        .styleRadiusScale = scale,
        .onClick = std::move(onClick),
    });
  }

} // namespace control_center

std::unique_ptr<Flex> Tab::createHeaderActions() { return nullptr; }
