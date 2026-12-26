#include "deco-theme.hpp"
#include <wayfire/core.hpp>
#include <wayfire/opengl.hpp>
#include <config.h>
#include <map>
#include <algorithm>
#include <cmath>

namespace wf
{
namespace decor
{
/** Create a new theme with the default parameters */
decoration_theme_t::decoration_theme_t()
{}

/** @return The available height for displaying the title */
int decoration_theme_t::get_title_height() const
{
    return title_height;
}

/** @return The available border for resizing */
int decoration_theme_t::get_border_size() const
{
    return border_size;
}

/** @return The available border for resizing */
void decoration_theme_t::set_buttons(button_type_t flags)
{
    button_flags = flags;
}

/**
 * Fill the given rectangle with the background color(s).
 *
 * @param fb The target framebuffer, must have been bound already
 * @param rectangle The rectangle to redraw.
 * @param scissor The GL scissor rectangle to use.
 * @param active Whether to use active or inactive colors
 */
void decoration_theme_t::render_background(const wf::render_target_t& fb,
    wf::geometry_t rectangle, const wf::geometry_t& scissor, bool active) const
{
    wf::color_t color = active ? active_color : inactive_color;
    OpenGL::render_begin(fb);
    fb.logic_scissor(scissor);
    OpenGL::render_rectangle(rectangle, color, fb.get_orthographic_projection());
    OpenGL::render_end();
}

/**
 * Render the given text on a cairo_surface_t with the given size.
 * The caller is responsible for freeing the memory afterwards.
 */
cairo_surface_t*decoration_theme_t::render_text(std::string text,
    int width, int height) const
{
    const auto format = CAIRO_FORMAT_ARGB32;
    auto surface = cairo_image_surface_create(format, width, height);

    if (height == 0)
    {
        return surface;
    }

    auto cr = cairo_create(surface);

    const float font_scale = 0.44; // Norvald: o título era 80% da barra (enorme no 2x)
    const float font_size  = height * font_scale;

    PangoFontDescription *font_desc;
    PangoLayout *layout;

    // render text
    font_desc = pango_font_description_from_string(((std::string)font).c_str());
    pango_font_description_set_absolute_size(font_desc, font_size * PANGO_SCALE);

    layout = pango_cairo_create_layout(cr);
    pango_layout_set_font_description(layout, font_desc);
    pango_layout_set_text(layout, text.c_str(), text.size());
    cairo_set_source_rgba(cr, 0xe2 / 255.0, 0xd2 / 255.0, 0xba / 255.0, 0.85); // Norvald: papel
    int tw = 0, th = 0; // Norvald: centrado na altura da barra, alinhado aos botões
    pango_layout_get_pixel_size(layout, &tw, &th);
    cairo_move_to(cr, 0, std::max(0, (height - th) / 2));
    pango_cairo_show_layout(cr, layout);
    pango_font_description_free(font_desc);
    g_object_unref(layout);
    cairo_destroy(cr);

    return surface;
}

// Norvald OS (22/12/2026): os botões da casca (Arquivos, Central) em todas as janelas. Pedido dele: "os botões,
// como a gente vai fazer?" — o decoration do Wayfire 0.9 desenhava bolinhas cinzas fixas. Aqui: sem fundo em
// repouso, ícone fino na cor do papel; no hover um quadro de papel a 13% (canto 7); o ✕ acende em vinho.
cairo_surface_t*decoration_theme_t::get_button_surface(button_type_t button,
    const button_state_t& state) const
{
    cairo_surface_t *button_surface = cairo_image_surface_create(
        CAIRO_FORMAT_ARGB32, state.width, state.height);
    auto cr = cairo_create(button_surface);
    cairo_set_antialias(cr, CAIRO_ANTIALIAS_BEST);
    cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
    cairo_paint(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_OVER);

    const double w = state.width, h = state.height, k = state.border; // k: px por px lógico
    const double t = std::clamp(std::fabs(state.hover_progress), 0.0, 1.0);
    const bool pressed = state.hover_progress < -1e-3;

    // fundo do hover: quadro arredondado
    if (t > 1e-3)
    {
        const double r = 6.0 * k, x = 0.5 * k, y = 0.5 * k, ww = w - k, hh = h - k;
        cairo_new_sub_path(cr);
        cairo_arc(cr, x + ww - r, y + r, r, -M_PI / 2, 0);
        cairo_arc(cr, x + ww - r, y + hh - r, r, 0, M_PI / 2);
        cairo_arc(cr, x + r, y + hh - r, r, M_PI / 2, M_PI);
        cairo_arc(cr, x + r, y + r, r, M_PI, 3 * M_PI / 2);
        cairo_close_path(cr);
        if (button == BUTTON_CLOSE)
        {
            cairo_set_source_rgba(cr, 0x7a / 255.0, 0x28 / 255.0, 0x30 / 255.0, (pressed ? 0.45 : 0.55) * t); // vinho (22/12, ele)
        } else
        {
            cairo_set_source_rgba(cr, 0xe2 / 255.0, 0xd2 / 255.0, 0xba / 255.0, (pressed ? 0.09 : 0.13) * t);
        }
        cairo_fill(cr);
    }

    // ícone: traço fino, papel (branco no ✕ aceso)
    const bool fechaAceso = false; // 22/12: o ✕ fica na cor do papel também sobre o vinho
    if (fechaAceso)
    {
        cairo_set_source_rgba(cr, 1, 1, 1, 0.95);
    } else
    {
        cairo_set_source_rgba(cr, 0xe2 / 255.0, 0xd2 / 255.0, 0xba / 255.0, 0.62 + 0.30 * t);
    }
    cairo_set_line_width(cr, 1.25 * k);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    const double cx = w / 2, cy = h / 2, a = 4.5 * k; // meio-lado do ícone: 9 px lógicos
    switch (button)
    {
      case BUTTON_CLOSE:
        cairo_move_to(cr, cx - a, cy - a);
        cairo_line_to(cr, cx + a, cy + a);
        cairo_move_to(cr, cx + a, cy - a);
        cairo_line_to(cr, cx - a, cy + a);
        break;

      case BUTTON_TOGGLE_MAXIMIZE:
      {
        const double r = 2.0 * k;
        cairo_new_sub_path(cr);
        cairo_arc(cr, cx + a - r, cy - a + r, r, -M_PI / 2, 0);
        cairo_arc(cr, cx + a - r, cy + a - r, r, 0, M_PI / 2);
        cairo_arc(cr, cx - a + r, cy + a - r, r, M_PI / 2, M_PI);
        cairo_arc(cr, cx - a + r, cy - a + r, r, M_PI, 3 * M_PI / 2);
        cairo_close_path(cr);
        break;
      }

      case BUTTON_MINIMIZE:
        cairo_move_to(cr, cx - a, cy);
        cairo_line_to(cr, cx + a, cy);
        break;

      default:
        assert(false);
    }

    cairo_stroke(cr);
    cairo_destroy(cr);
    return button_surface;
}
}
}
