#include "apps/app_proprio.h"

namespace norvald::apps {

  void AppProprio::porta(const std::string& /*pedido*/, Responder responder) {
    responder("{\"certo\":false,\"erro\":\"Este app não responde pedidos.\"}\n");
  }

} // namespace norvald::apps
