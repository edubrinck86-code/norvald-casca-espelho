#include "compositors/wayfire/wayfire_frame_codec.h"
#include "tests/test_check.h"

#include <string>

using compositors::wayfire::WayfireFrameCodec;

int main() {
  // Cabeçalho little-endian de 4 bytes: 0x0102 = 258 bytes de JSON.
  const std::string big(258, 'x');
  const std::string frame = WayfireFrameCodec::encode(big);
  TEST_CHECK(frame.size() == 262);
  TEST_CHECK(frame[0] == '\x02' && frame[1] == '\x01' && frame[2] == '\0' && frame[3] == '\0');

  // Meia moldura não entrega nada; o resto completa.
  WayfireFrameCodec codec;
  TEST_CHECK(codec.feed(frame.substr(0, 100)));
  TEST_CHECK(!codec.next().has_value());
  TEST_CHECK(codec.feed(frame.substr(100)));
  TEST_CHECK(codec.next() == std::optional<std::string>(big));
  TEST_CHECK(!codec.next().has_value());

  // Várias molduras numa leitura só, e cabeçalho partido ao meio.
  const std::string two = WayfireFrameCodec::encode("{\"a\":1}") + WayfireFrameCodec::encode("{\"b\":2}");
  TEST_CHECK(codec.feed(two.substr(0, 2)));
  TEST_CHECK(!codec.next().has_value());
  TEST_CHECK(codec.feed(two.substr(2)));
  TEST_CHECK(codec.next() == std::optional<std::string>("{\"a\":1}"));
  TEST_CHECK(codec.next() == std::optional<std::string>("{\"b\":2}"));
  TEST_CHECK(!codec.next().has_value());

  // Tamanho absurdo = fluxo corrompido: recusa e não cresce o buffer.
  WayfireFrameCodec corrupt;
  TEST_CHECK(!corrupt.feed(std::string("\xff\xff\xff\xff", 4)));
  TEST_CHECK(!corrupt.next().has_value());
  TEST_CHECK(!corrupt.feed("{}"));
  corrupt.clear();
  TEST_CHECK(corrupt.feed(WayfireFrameCodec::encode("{}")));
  TEST_CHECK(corrupt.next() == std::optional<std::string>("{}"));
  return 0;
}
