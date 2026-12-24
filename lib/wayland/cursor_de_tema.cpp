#include "wayland/cursor_de_tema.h"

#include "core/log.h"
#include "cursor-shape-v1-client-protocol.h"

#include <array>
#include <cstdlib>
#include <wayland-client.h>
#include <wayland-cursor.h>

namespace {
  constexpr Logger kLog("cursor");
  // Imagem em dobro para a Retina; na tela 1x o compositor reduz.
  constexpr std::int32_t kEscala = 2;
  constexpr int kTamanhoPadrao = 24;
} // namespace

CursorDeTema::~CursorDeTema() { soltar(); }

void CursorDeTema::ligar(wl_compositor* compositor, wl_shm* shm) {
  m_compositor = compositor;
  m_shm = shm;
}

std::span<const char* const> CursorDeTema::nomes(std::uint32_t forma) noexcept {
  static constexpr std::array kSeta{"default", "left_ptr"};
  static constexpr std::array kMenu{"context-menu", "left_ptr"};
  static constexpr std::array kAjuda{"help", "question_arrow"};
  static constexpr std::array kMao{"pointer", "hand2"};
  static constexpr std::array kAndamento{"progress", "left_ptr_watch"};
  static constexpr std::array kEspera{"wait", "watch"};
  static constexpr std::array kCelula{"cell", "crosshair"};
  static constexpr std::array kMira{"crosshair", "cross"};
  static constexpr std::array kTexto{"text", "xterm"};
  static constexpr std::array kTextoVertical{"vertical-text", "xterm"};
  static constexpr std::array kAtalho{"alias", "left_ptr"};
  static constexpr std::array kCopia{"copy", "left_ptr"};
  static constexpr std::array kMover{"move", "fleur"};
  static constexpr std::array kNaoSolta{"no-drop", "not-allowed"};
  static constexpr std::array kProibido{"not-allowed", "crossed_circle"};
  static constexpr std::array kPegar{"grab", "hand1"};
  static constexpr std::array kPegando{"grabbing", "fleur"};
  static constexpr std::array kL{"e-resize", "right_side"};
  static constexpr std::array kN{"n-resize", "top_side"};
  static constexpr std::array kNe{"ne-resize", "top_right_corner"};
  static constexpr std::array kNo{"nw-resize", "top_left_corner"};
  static constexpr std::array kS{"s-resize", "bottom_side"};
  static constexpr std::array kSe{"se-resize", "bottom_right_corner"};
  static constexpr std::array kSo{"sw-resize", "bottom_left_corner"};
  static constexpr std::array kO{"w-resize", "left_side"};
  static constexpr std::array kLo{"ew-resize", "sb_h_double_arrow"};
  static constexpr std::array kNs{"ns-resize", "sb_v_double_arrow"};
  static constexpr std::array kNeso{"nesw-resize", "fd_double_arrow"};
  static constexpr std::array kNose{"nwse-resize", "bd_double_arrow"};
  static constexpr std::array kColuna{"col-resize", "sb_h_double_arrow"};
  static constexpr std::array kLinha{"row-resize", "sb_v_double_arrow"};
  static constexpr std::array kRolar{"all-scroll", "fleur"};
  static constexpr std::array kMais{"zoom-in", "left_ptr"};
  static constexpr std::array kMenos{"zoom-out", "left_ptr"};

  switch (forma) {
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_CONTEXT_MENU: return kMenu;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_HELP: return kAjuda;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_POINTER: return kMao;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_PROGRESS: return kAndamento;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_WAIT: return kEspera;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_CELL: return kCelula;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_CROSSHAIR: return kMira;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_TEXT: return kTexto;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_VERTICAL_TEXT: return kTextoVertical;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_ALIAS: return kAtalho;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_COPY: return kCopia;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_MOVE: return kMover;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_NO_DROP: return kNaoSolta;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_NOT_ALLOWED: return kProibido;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_GRAB: return kPegar;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_GRABBING: return kPegando;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_E_RESIZE: return kL;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_N_RESIZE: return kN;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_NE_RESIZE: return kNe;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_NW_RESIZE: return kNo;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_S_RESIZE: return kS;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_SE_RESIZE: return kSe;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_SW_RESIZE: return kSo;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_W_RESIZE: return kO;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_EW_RESIZE: return kLo;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_NS_RESIZE: return kNs;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_NESW_RESIZE: return kNeso;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_NWSE_RESIZE: return kNose;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_COL_RESIZE: return kColuna;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_ROW_RESIZE: return kLinha;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_ALL_SCROLL: return kRolar;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_ZOOM_IN: return kMais;
  case WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_ZOOM_OUT: return kMenos;
  default: return kSeta;
  }
}

bool CursorDeTema::carregar() {
  if (m_tentou) {
    return m_tema != nullptr;
  }
  m_tentou = true;
  int tamanho = kTamanhoPadrao;
  if (const char* v = std::getenv("XCURSOR_SIZE"); v != nullptr) {
    if (const int n = std::atoi(v); n > 0 && n <= 256) {
      tamanho = n;
    }
  }
  m_tema = wl_cursor_theme_load(std::getenv("XCURSOR_THEME"), tamanho * kEscala, m_shm);
  if (m_tema == nullptr) {
    kLog.warn("tema de cursor não abriu; o cursor fica como o compositor deixar");
    return false;
  }
  m_superficie = wl_compositor_create_surface(m_compositor);
  return m_superficie != nullptr;
}

wl_cursor* CursorDeTema::achar(std::uint32_t forma) {
  if (const auto it = m_achados.find(forma); it != m_achados.end()) {
    return it->second;
  }
  wl_cursor* achado = nullptr;
  for (const char* nome : nomes(forma)) {
    achado = wl_cursor_theme_get_cursor(m_tema, nome);
    if (achado != nullptr) {
      break;
    }
  }
  if (achado == nullptr && forma != WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_DEFAULT) {
    achado = achar(WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_DEFAULT);
  }
  m_achados.emplace(forma, achado);
  return achado;
}

void CursorDeTema::mostrar(wl_pointer* ponteiro, std::uint32_t serial, std::uint32_t forma) {
  if (!ligado() || ponteiro == nullptr || !carregar() || m_superficie == nullptr) {
    return;
  }
  wl_cursor* cursor = achar(forma);
  if (cursor == nullptr || cursor->image_count == 0) {
    return;
  }
  wl_cursor_image* imagem = cursor->images[0];
  wl_buffer* desenho = wl_cursor_image_get_buffer(imagem);
  if (desenho == nullptr) {
    return;
  }
  // Escala que não divide o tamanho é erro de protocolo e derrubaria a casca.
  const bool divide = imagem->width % kEscala == 0 && imagem->height % kEscala == 0;
  const std::int32_t escala = divide ? kEscala : 1;
  wl_surface_set_buffer_scale(m_superficie, escala);
  wl_surface_attach(m_superficie, desenho, 0, 0);
  wl_surface_damage_buffer(
      m_superficie, 0, 0, static_cast<std::int32_t>(imagem->width), static_cast<std::int32_t>(imagem->height)
  );
  wl_surface_commit(m_superficie);
  wl_pointer_set_cursor(
      ponteiro, serial, m_superficie, static_cast<std::int32_t>(imagem->hotspot_x) / escala,
      static_cast<std::int32_t>(imagem->hotspot_y) / escala
  );
}

void CursorDeTema::soltar() {
  m_achados.clear();
  if (m_superficie != nullptr) {
    wl_surface_destroy(m_superficie);
    m_superficie = nullptr;
  }
  if (m_tema != nullptr) {
    wl_cursor_theme_destroy(m_tema);
    m_tema = nullptr;
  }
  m_tentou = false;
  m_compositor = nullptr;
  m_shm = nullptr;
}
