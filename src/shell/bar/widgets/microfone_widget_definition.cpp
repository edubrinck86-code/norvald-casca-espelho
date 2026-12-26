#include "shell/bar/widgets/microfone_widget_definition.h"

const noctalia::bar::WidgetDefinition<std::monostate>& microfoneWidgetDefinition() {
  static const noctalia::bar::WidgetDefinition<std::monostate> definition{
      .type = "microphone",
  };
  return definition;
}
