#include "compositors/wayfire/wayfire_frame_codec.h"

#include <cstdint>

namespace compositors::wayfire {

  namespace {

    constexpr std::size_t kHeaderSize = 4;

    std::uint32_t readLength(const std::string& buffer) {
      // Montado byte a byte: não depende da ordem de bytes da máquina.
      return static_cast<std::uint32_t>(static_cast<unsigned char>(buffer[0]))
          | (static_cast<std::uint32_t>(static_cast<unsigned char>(buffer[1])) << 8)
          | (static_cast<std::uint32_t>(static_cast<unsigned char>(buffer[2])) << 16)
          | (static_cast<std::uint32_t>(static_cast<unsigned char>(buffer[3])) << 24);
    }

  } // namespace

  std::string WayfireFrameCodec::encode(std::string_view json) {
    const auto size = static_cast<std::uint32_t>(json.size());
    std::string frame;
    frame.reserve(kHeaderSize + json.size());
    for (int shift = 0; shift < 32; shift += 8) {
      frame.push_back(static_cast<char>((size >> shift) & 0xFFU));
    }
    frame.append(json);
    return frame;
  }

  bool WayfireFrameCodec::feed(std::string_view bytes) {
    if (m_corrupt) {
      return false;
    }
    m_buffer.append(bytes);
    if (m_buffer.size() >= kHeaderSize && readLength(m_buffer) > kMaxFrameBytes) {
      m_corrupt = true;
      m_buffer.clear();
      return false;
    }
    return true;
  }

  std::optional<std::string> WayfireFrameCodec::next() {
    if (m_corrupt || m_buffer.size() < kHeaderSize) {
      return std::nullopt;
    }
    const std::size_t length = readLength(m_buffer);
    if (length > kMaxFrameBytes) {
      m_corrupt = true;
      m_buffer.clear();
      return std::nullopt;
    }
    if (m_buffer.size() < kHeaderSize + length) {
      return std::nullopt;
    }
    std::string payload = m_buffer.substr(kHeaderSize, length);
    m_buffer.erase(0, kHeaderSize + length);
    // Moldura seguinte já pode ter um tamanho inválido no cabeçalho.
    if (m_buffer.size() >= kHeaderSize && readLength(m_buffer) > kMaxFrameBytes) {
      m_corrupt = true;
      m_buffer.clear();
    }
    return payload;
  }

  void WayfireFrameCodec::clear() {
    m_buffer.clear();
    m_corrupt = false;
  }

} // namespace compositors::wayfire
