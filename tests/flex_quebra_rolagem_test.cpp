// Norvald (22/12/2026): o Arquivos não rolava. O Flex com quebra só quebrava com largura exata; dentro de uma coluna
// alinhada ao início ele recebe só o máximo, media uma fileira e a rolagem achava que a lista cabia.
#include "render/core/renderer.h"
#include "tests/test_check.h"
#include "ui/controls/box.h"
#include "ui/controls/flex.h"
#include "ui/controls/scroll_view.h"

#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <memory>
#include <string_view>
#include <vector>

namespace {

  class StubRenderer final : public Renderer {
  public:
    TextMetrics measureText(
        std::string_view, float fontSize, const TextFont&, float, int, TextAlign, TextEllipsize, bool
    ) override {
      return TextMetrics{.bottom = fontSize};
    }

    TextMetrics measureFont(float fontSize, const TextFont&) override { return TextMetrics{.bottom = fontSize}; }

    void measureTextCursorStops(
        std::string_view, float, const std::vector<std::size_t>&, std::vector<float>&, const TextFont&
    ) override {}

    void measureTextCursorStopsWrapped(
        std::string_view, float, const std::vector<std::size_t>&, float, std::vector<TextCursorStop>&, const TextFont&
    ) override {}

    TextMetrics measureGlyph(char32_t, float) override { return TextMetrics{}; }

    TextureManager& textureManager() override { std::abort(); }
    float renderScale() const noexcept override { return 1.0F; }
  };

  // n fichas de 100x50 com vão de 10 numa área de 330x120: cabem 3 por fileira
  std::unique_ptr<ScrollView> lista(Renderer& renderer, int n) {
    auto rolagem = std::make_unique<ScrollView>();
    rolagem->setScrollbarVisible(false);
    rolagem->content()->setAlign(FlexAlign::Start);
    auto grade = std::make_unique<Flex>();
    grade->setDirection(FlexDirection::Horizontal);
    grade->setAlign(FlexAlign::Start);
    grade->setWrap(true);
    grade->setGap(10.0F);
    for (int i = 0; i < n; ++i) {
      auto ficha = std::make_unique<Box>();
      ficha->setSize(100.0F, 50.0F);
      grade->addChild(std::move(ficha));
    }
    rolagem->content()->addChild(std::move(grade));
    rolagem->setSize(330.0F, 120.0F);
    rolagem->layout(renderer);
    return rolagem;
  }

} // namespace

int main() {
  StubRenderer renderer;

  // 12 fichas = 4 fileiras: 4*50 + 3*10 = 230, maior que os 120 visíveis
  const auto cheia = lista(renderer, 12);
  TEST_CHECK(std::abs(cheia->content()->height() - 230.0F) < 1.0F);
  TEST_CHECK(cheia->scrollable());

  // uma fileira que cabe continua do tamanho dela, sem esticar até o máximo
  const auto curta = lista(renderer, 2);
  TEST_CHECK(std::abs(curta->content()->height() - 50.0F) < 1.0F);
  TEST_CHECK(std::abs(curta->content()->children().back()->width() - 210.0F) < 1.0F);
  TEST_CHECK(!curta->scrollable());
  return 0;
}
