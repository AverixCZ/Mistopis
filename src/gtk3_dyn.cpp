#include "gtk3_dyn.hpp"
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace gtk3 {

namespace {

#ifdef _WIN32
using LibHandle = HMODULE;

LibHandle open_lib(const char* name, const char** err_msg) {
    LibHandle h = LoadLibraryA(name);
    if (!h && err_msg && !*err_msg) {
        *err_msg = name;
    }
    return h;
}

template <typename Fn>
bool load_sym(LibHandle lib, const char* name, Fn& out, const char** err_msg) {
    FARPROC sym = GetProcAddress(lib, name);
    if (!sym) {
        if (err_msg) *err_msg = name;
        return false;
    }
    out = reinterpret_cast<Fn>(reinterpret_cast<void(*)()>(sym));
    return true;
}
#else
using LibHandle = void*;

LibHandle open_lib(const char* name, const char** err_msg) {
    LibHandle h = dlopen(name, RTLD_NOW | RTLD_GLOBAL);
    if (!h && err_msg && !*err_msg) {
        *err_msg = dlerror();
    }
    return h;
}

template <typename Fn>
bool load_sym(LibHandle lib, const char* name, Fn& out, const char** err_msg) {
    void* sym = dlsym(lib, name);
    if (!sym) {
        if (err_msg) *err_msg = name;
        return false;
    }
    out = reinterpret_cast<Fn>(sym);
    return true;
}
#endif

} // namespace

bool load_api(Api& a, const char** err_msg) {
    if (err_msg) *err_msg = nullptr;
#ifdef _WIN32
    LibHandle lib_gtk        = open_lib("libgtk-3-0.dll", err_msg);
    LibHandle lib_gdk        = open_lib("libgdk-3-0.dll", err_msg);
    LibHandle lib_pixbuf     = open_lib("libgdk_pixbuf-2.0-0.dll", err_msg);
    LibHandle lib_gobj       = open_lib("libgobject-2.0-0.dll", err_msg);
    LibHandle lib_glib       = open_lib("libglib-2.0-0.dll", err_msg);
    LibHandle lib_cairo      = open_lib("libcairo-2.dll", err_msg);
    LibHandle lib_pango      = open_lib("libpango-1.0-0.dll", err_msg);
    LibHandle lib_pangocairo = open_lib("libpangocairo-1.0-0.dll", err_msg);
#else
    LibHandle lib_gtk        = open_lib("libgtk-3.so.0", err_msg);
    LibHandle lib_gdk        = open_lib("libgdk-3.so.0", err_msg);
    LibHandle lib_pixbuf     = open_lib("libgdk_pixbuf-2.0.so.0", err_msg);
    LibHandle lib_gobj       = open_lib("libgobject-2.0.so.0", err_msg);
    LibHandle lib_glib       = open_lib("libglib-2.0.so.0", err_msg);
    LibHandle lib_cairo      = open_lib("libcairo.so.2", err_msg);
    LibHandle lib_pango      = open_lib("libpango-1.0.so.0", err_msg);
    LibHandle lib_pangocairo = open_lib("libpangocairo-1.0.so.0", err_msg);
#endif

    if (!lib_gtk || !lib_gdk || !lib_pixbuf || !lib_gobj || !lib_glib || !lib_cairo || !lib_pango || !lib_pangocairo) {
        return false;
    }

#define LOAD(LIB, NAME) if (!load_sym(LIB, #NAME, a.NAME, err_msg)) return false

    // GTK
    LOAD(lib_gtk, gtk_init);
    LOAD(lib_gtk, gtk_main);
    LOAD(lib_gtk, gtk_main_quit);
    LOAD(lib_gtk, gtk_window_new);
    LOAD(lib_gtk, gtk_window_set_title);
    LOAD(lib_gtk, gtk_window_set_default_size);
    LOAD(lib_gtk, gtk_container_add);
    LOAD(lib_gtk, gtk_container_set_border_width);
    LOAD(lib_gtk, gtk_box_new);
    LOAD(lib_gtk, gtk_box_pack_start);
    LOAD(lib_gtk, gtk_box_pack_end);
    LOAD(lib_gtk, gtk_widget_show_all);
    LOAD(lib_gtk, gtk_widget_show);
    LOAD(lib_gtk, gtk_widget_hide);
    LOAD(lib_gtk, gtk_widget_set_sensitive);
    LOAD(lib_gtk, gtk_widget_set_size_request);
    LOAD(lib_gtk, gtk_widget_queue_draw);
    LOAD(lib_gtk, gtk_widget_add_events);
    LOAD(lib_gtk, gtk_widget_get_allocated_width);
    LOAD(lib_gtk, gtk_widget_get_allocated_height);
    LOAD(lib_gtk, gtk_widget_set_hexpand);
    LOAD(lib_gtk, gtk_widget_set_vexpand);
    LOAD(lib_gtk, gtk_widget_set_tooltip_text);
    LOAD(lib_gtk, gtk_widget_set_margin_top);
    LOAD(lib_gtk, gtk_widget_set_margin_bottom);
    LOAD(lib_gtk, gtk_widget_set_margin_start);
    LOAD(lib_gtk, gtk_widget_set_margin_end);
    LOAD(lib_gtk, gtk_widget_set_can_focus);
    LOAD(lib_gtk, gtk_widget_grab_focus);
    LOAD(lib_gtk, gtk_widget_has_focus);

    LOAD(lib_gtk, gtk_widget_get_style_context);
    LOAD(lib_gtk, gtk_style_context_add_class);
    LOAD(lib_gtk, gtk_style_context_remove_class);
    LOAD(lib_gtk, gtk_style_context_add_provider_for_screen);
    LOAD(lib_gtk, gtk_css_provider_new);
    LOAD(lib_gtk, gtk_css_provider_load_from_data);

    LOAD(lib_gtk, gtk_drawing_area_new);
    LOAD(lib_gtk, gtk_button_new_with_label);
    LOAD(lib_gtk, gtk_button_set_label);
    LOAD(lib_gtk, gtk_toggle_button_new_with_label);
    LOAD(lib_gtk, gtk_toggle_button_get_active);
    LOAD(lib_gtk, gtk_toggle_button_set_active);
    LOAD(lib_gtk, gtk_check_button_new_with_label);
    LOAD(lib_gtk, gtk_label_new);
    LOAD(lib_gtk, gtk_label_set_text);
    LOAD(lib_gtk, gtk_label_set_markup);
    LOAD(lib_gtk, gtk_label_set_xalign);
    LOAD(lib_gtk, gtk_label_set_line_wrap);
    LOAD(lib_gtk, gtk_separator_new);
    LOAD(lib_gtk, gtk_scrolled_window_new);
    LOAD(lib_gtk, gtk_scrolled_window_set_policy);
    LOAD(lib_gtk, gtk_combo_box_text_new);
    LOAD(lib_gtk, gtk_combo_box_text_append_text);
    LOAD(lib_gtk, gtk_combo_box_get_active);
    LOAD(lib_gtk, gtk_combo_box_set_active);
    LOAD(lib_gtk, gtk_progress_bar_new);
    LOAD(lib_gtk, gtk_progress_bar_set_fraction);
    LOAD(lib_gtk, gtk_progress_bar_set_text);
    LOAD(lib_gtk, gtk_progress_bar_set_show_text);
    LOAD(lib_gtk, gtk_entry_new);
    LOAD(lib_gtk, gtk_entry_get_text);
    LOAD(lib_gtk, gtk_entry_set_text);
    LOAD(lib_gtk, gtk_entry_set_placeholder_text);

    // GDK
    LOAD(lib_gdk, gdk_screen_get_default);
    LOAD(lib_gdk, gdk_cairo_set_source_pixbuf);
    LOAD(lib_gdk, gdk_cairo_surface_create_from_pixbuf);
    LOAD(lib_gdk, gdk_event_get_coords);
    LOAD(lib_gdk, gdk_event_get_button);
    LOAD(lib_gdk, gdk_event_get_scroll_direction);
    LOAD(lib_gdk, gdk_event_get_scroll_deltas);
    LOAD(lib_gdk, gdk_event_get_keyval);

    // GdkPixbuf
    LOAD(lib_pixbuf, gdk_pixbuf_new_from_file);
    LOAD(lib_pixbuf, gdk_pixbuf_get_width);
    LOAD(lib_pixbuf, gdk_pixbuf_get_height);

    // GObject / GLib
    LOAD(lib_gobj, g_signal_connect_data);
    LOAD(lib_gobj, g_object_unref);
    LOAD(lib_glib, g_error_free);
    LOAD(lib_glib, g_log_set_handler);
    LOAD(lib_glib, g_log_default_handler);

    // Cairo
    LOAD(lib_cairo, cairo_save);
    LOAD(lib_cairo, cairo_restore);
    LOAD(lib_cairo, cairo_translate);
    LOAD(lib_cairo, cairo_scale);
    LOAD(lib_cairo, cairo_set_source_rgb);
    LOAD(lib_cairo, cairo_set_source_rgba);
    LOAD(lib_cairo, cairo_set_source_surface);
    LOAD(lib_cairo, cairo_surface_destroy);
    LOAD(lib_cairo, cairo_get_source);
    LOAD(lib_cairo, cairo_pattern_set_filter);
    LOAD(lib_cairo, cairo_paint);
    LOAD(lib_cairo, cairo_rectangle);
    LOAD(lib_cairo, cairo_fill);
    LOAD(lib_cairo, cairo_stroke);
    LOAD(lib_cairo, cairo_fill_preserve);
    LOAD(lib_cairo, cairo_arc);
    LOAD(lib_cairo, cairo_move_to);
    LOAD(lib_cairo, cairo_line_to);
    LOAD(lib_cairo, cairo_new_path);
    LOAD(lib_cairo, cairo_close_path);
    LOAD(lib_cairo, cairo_set_line_width);
    LOAD(lib_cairo, cairo_set_line_cap);
    LOAD(lib_cairo, cairo_set_line_join);
    LOAD(lib_cairo, cairo_set_dash);
    LOAD(lib_cairo, cairo_clip);

    // Pango / PangoCairo
    LOAD(lib_pango, pango_font_description_from_string);
    LOAD(lib_pango, pango_font_description_set_size);
    LOAD(lib_pango, pango_font_description_free);
    LOAD(lib_pango, pango_layout_set_font_description);
    LOAD(lib_pango, pango_layout_set_text);
    LOAD(lib_pango, pango_layout_get_pixel_size);
    LOAD(lib_pangocairo, pango_cairo_create_layout);
    LOAD(lib_pangocairo, pango_cairo_show_layout);

#undef LOAD
    return true;
}

} // namespace gtk3
