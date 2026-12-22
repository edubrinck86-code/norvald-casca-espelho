#pragma once

#include <cstdint>
#include <span>
#include <unordered_map>

struct wl_compositor;
struct wl_cursor;
struct wl_cursor_theme;
struct wl_pointer;
struct wl_shm;
struct wl_surface;

// Desenha o cursor a partir do tema quando o compositor não tem cursor-shape-v1 (21/12/2026: o Wayfire 0.9 não tem,
// e o cursor de redimensionar ficava preso ao passar da borda de uma janela para o dock).
class CursorDeTema {
public:
  ~CursorDeTema();
  CursorDeTema() = default;
  CursorDeTema(const CursorDeTema&) = delete;
  CursorDeTema& operator=(const CursorDeTema&) = delete;

  void ligar(wl_compositor* compositor, wl_shm* shm);
  [[nodiscard]] bool ligado() const noexcept { return m_compositor != nullptr && m_shm != nullptr; }
  void mostrar(wl_pointer* ponteiro, std::uint32_t serial, std::uint32_t forma);
  void soltar();

  // Nomes do tema para a forma do wp_cursor_shape_device_v1, do preferido ao antigo.
  [[nodiscard]] static std::span<const char* const> nomes(std::uint32_t forma) noexcept;

private:
  bool carregar();
  wl_cursor* achar(std::uint32_t forma);

  wl_compositor* m_compositor = nullptr;
  wl_shm* m_shm = nullptr;
  wl_cursor_theme* m_tema = nullptr;
  wl_surface* m_superficie = nullptr;
  bool m_tentou = false;
  std::unordered_map<std::uint32_t, wl_cursor*> m_achados;
};
