#include "shell/bar/widgets/secretaria_widget_definition.h"

const noctalia::bar::WidgetDefinition<std::monostate>& secretariaWidgetDefinition() {
  static const noctalia::bar::WidgetDefinition<std::monostate> definition{
      .type = "secretaria",
  };
  return definition;
}
