#include "shell/norvald/dock_lixeira.h"

#include "config/config_types.h"
#include "ui/builders.h"
#include "ui/controls/flex.h"
#include "ui/norvald_relevo.h"

#include <cmath>

namespace norvald::dock {

  namespace {
    constexpr float kLargura = 3.0F;
    constexpr float kParte = 0.72F; // da altura do ícone, como no protótipo
  } // namespace

  bool temLixeira(const shell::dock::DockSnapshot& itens) noexcept {
    return !itens.items.empty() && itens.items.back().idLower == kLixeira;
  }

  std::int32_t espacoDaLinha(const shell::dock::DockSnapshot& itens) noexcept {
    return temLixeira(itens) ? static_cast<std::int32_t>(kLargura) : 0;
  }

  std::unique_ptr<Flex> linha(const DockConfig& cfg, bool vertical) {
    const float comprida = std::round(static_cast<float>(cfg.iconSize) * kParte);
    auto f = ui::row({});
    f->setSize(vertical ? comprida : kLargura, vertical ? kLargura : comprida);
    norvald::relevo::poco(*f, kLargura * 0.5F, 0.3F);
    return f;
  }

} // namespace norvald::dock
