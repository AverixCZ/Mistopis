#pragma once

#include <cstdint>
#include <cstddef>

namespace gtk3 {

using gboolean = int;
using gint = int;
using guint = unsigned int;
using gulong = unsigned long;
using gssize = ptrdiff_t;
using gdouble = double;
using gpointer = void*;
using GCallback = void (*)();
using GClosureNotify = void (*)(gpointer, void*);
using GLogFunc = void (*)(const char* log_domain, int log_level, const char* message, gpointer user_data);

constexpr int G_LOG_LEVEL_WARNING = 1 << 4;
constexpr int PANGO_SCALE = 1024;

struct GtkWidget;
struct GtkWindow;
struct GtkContainer;
struct GtkBox;
struct GtkStyleContext;
struct GtkStyleProvider;
struct GtkCssProvider;
struct GdkScreen;
struct GdkEvent;
struct GdkPixbuf;
struct GError {
    uint32_t domain;
    int code;
    char* message;
};
struct cairo_t;
struct cairo_surface_t;
struct cairo_pattern_t;
struct PangoLayout;
struct PangoFontDescription;

constexpr int GTK_WINDOW_TOPLEVEL = 0;
constexpr int GTK_ORIENTATION_HORIZONTAL = 0;
constexpr int GTK_ORIENTATION_VERTICAL = 1;
constexpr guint GTK_STYLE_PROVIDER_PRIORITY_APPLICATION = 600;
constexpr int GTK_POLICY_AUTOMATIC = 1;
constexpr int GTK_POLICY_NEVER = 2;

constexpr gint GDK_POINTER_MOTION_MASK = 1 << 2;
constexpr gint GDK_BUTTON_PRESS_MASK   = 1 << 8;
constexpr gint GDK_BUTTON_RELEASE_MASK = 1 << 9;
constexpr gint GDK_KEY_PRESS_MASK      = 1 << 10;
constexpr gint GDK_LEAVE_NOTIFY_MASK   = 1 << 13;
constexpr gint GDK_SCROLL_MASK         = 1 << 21;
constexpr gint GDK_SMOOTH_SCROLL_MASK  = 1 << 23;

constexpr int GDK_SCROLL_UP     = 0;
constexpr int GDK_SCROLL_DOWN   = 1;
constexpr int GDK_SCROLL_SMOOTH = 4;

constexpr int CAIRO_LINE_CAP_ROUND  = 1;
constexpr int CAIRO_LINE_JOIN_ROUND = 1;
constexpr int CAIRO_FILTER_BILINEAR = 4;

constexpr guint GDK_KEY_space    = 0x020;
constexpr guint GDK_KEY_plus     = 0x02b;
constexpr guint GDK_KEY_minus    = 0x02d;
constexpr guint GDK_KEY_1        = 0x031;
constexpr guint GDK_KEY_2        = 0x032;
constexpr guint GDK_KEY_3        = 0x033;
constexpr guint GDK_KEY_4        = 0x034;
constexpr guint GDK_KEY_equal    = 0x03d;
constexpr guint GDK_KEY_H        = 0x048;
constexpr guint GDK_KEY_N        = 0x04e;
constexpr guint GDK_KEY_R        = 0x052;
constexpr guint GDK_KEY_h        = 0x068;
constexpr guint GDK_KEY_n        = 0x06e;
constexpr guint GDK_KEY_r        = 0x072;
constexpr guint GDK_KEY_Return   = 0xff0d;
constexpr guint GDK_KEY_KP_Enter = 0xff8d;
constexpr guint GDK_KEY_Escape   = 0xff1b;

struct Api {
    // GTK
    void (*gtk_init)(int* argc, char*** argv) = nullptr;
    void (*gtk_main)() = nullptr;
    void (*gtk_main_quit)() = nullptr;
    GtkWidget* (*gtk_window_new)(int type) = nullptr;
    void (*gtk_window_set_title)(GtkWidget* win, const char* title) = nullptr;
    void (*gtk_window_set_default_size)(GtkWidget* win, gint w, gint h) = nullptr;
    void (*gtk_container_add)(GtkWidget* container, GtkWidget* widget) = nullptr;
    void (*gtk_container_set_border_width)(GtkWidget* container, guint bw) = nullptr;
    GtkWidget* (*gtk_box_new)(int orientation, gint spacing) = nullptr;
    void (*gtk_box_pack_start)(GtkWidget* box, GtkWidget* child, gboolean expand, gboolean fill, guint padding) = nullptr;
    void (*gtk_box_pack_end)(GtkWidget* box, GtkWidget* child, gboolean expand, gboolean fill, guint padding) = nullptr;
    void (*gtk_widget_show_all)(GtkWidget* w) = nullptr;
    void (*gtk_widget_show)(GtkWidget* w) = nullptr;
    void (*gtk_widget_hide)(GtkWidget* w) = nullptr;
    void (*gtk_widget_set_sensitive)(GtkWidget* w, gboolean sensitive) = nullptr;
    void (*gtk_widget_set_size_request)(GtkWidget* w, gint width, gint height) = nullptr;
    void (*gtk_widget_queue_draw)(GtkWidget* w) = nullptr;
    void (*gtk_widget_add_events)(GtkWidget* w, gint events) = nullptr;
    gint (*gtk_widget_get_allocated_width)(GtkWidget* w) = nullptr;
    gint (*gtk_widget_get_allocated_height)(GtkWidget* w) = nullptr;
    void (*gtk_widget_set_hexpand)(GtkWidget* w, gboolean expand) = nullptr;
    void (*gtk_widget_set_vexpand)(GtkWidget* w, gboolean expand) = nullptr;
    void (*gtk_widget_set_tooltip_text)(GtkWidget* w, const char* text) = nullptr;
    void (*gtk_widget_set_margin_top)(GtkWidget* w, gint m) = nullptr;
    void (*gtk_widget_set_margin_bottom)(GtkWidget* w, gint m) = nullptr;
    void (*gtk_widget_set_margin_start)(GtkWidget* w, gint m) = nullptr;
    void (*gtk_widget_set_margin_end)(GtkWidget* w, gint m) = nullptr;
    void (*gtk_widget_set_can_focus)(GtkWidget* w, gboolean can_focus) = nullptr;
    void (*gtk_widget_grab_focus)(GtkWidget* w) = nullptr;
    gboolean (*gtk_widget_has_focus)(GtkWidget* w) = nullptr;

    GtkStyleContext* (*gtk_widget_get_style_context)(GtkWidget* w) = nullptr;
    void (*gtk_style_context_add_class)(GtkStyleContext* ctx, const char* cls) = nullptr;
    void (*gtk_style_context_remove_class)(GtkStyleContext* ctx, const char* cls) = nullptr;
    void (*gtk_style_context_add_provider_for_screen)(GdkScreen* screen, GtkStyleProvider* prov, guint prio) = nullptr;
    GtkCssProvider* (*gtk_css_provider_new)() = nullptr;
    gboolean (*gtk_css_provider_load_from_data)(GtkCssProvider* prov, const char* data, gssize len, GError** err) = nullptr;

    GtkWidget* (*gtk_drawing_area_new)() = nullptr;
    GtkWidget* (*gtk_button_new_with_label)(const char* label) = nullptr;
    void (*gtk_button_set_label)(GtkWidget* btn, const char* label) = nullptr;
    GtkWidget* (*gtk_toggle_button_new_with_label)(const char* label) = nullptr;
    gboolean (*gtk_toggle_button_get_active)(GtkWidget* btn) = nullptr;
    void (*gtk_toggle_button_set_active)(GtkWidget* btn, gboolean active) = nullptr;
    GtkWidget* (*gtk_check_button_new_with_label)(const char* label) = nullptr;
    GtkWidget* (*gtk_label_new)(const char* str) = nullptr;
    void (*gtk_label_set_text)(GtkWidget* lbl, const char* str) = nullptr;
    void (*gtk_label_set_markup)(GtkWidget* lbl, const char* str) = nullptr;
    void (*gtk_label_set_xalign)(GtkWidget* lbl, float xalign) = nullptr;
    void (*gtk_label_set_line_wrap)(GtkWidget* lbl, gboolean wrap) = nullptr;
    GtkWidget* (*gtk_separator_new)(int orientation) = nullptr;
    GtkWidget* (*gtk_scrolled_window_new)(void* hadj, void* vadj) = nullptr;
    void (*gtk_scrolled_window_set_policy)(GtkWidget* sw, int hpolicy, int vpolicy) = nullptr;
    GtkWidget* (*gtk_combo_box_text_new)() = nullptr;
    void (*gtk_combo_box_text_append_text)(GtkWidget* cb, const char* text) = nullptr;
    gint (*gtk_combo_box_get_active)(GtkWidget* cb) = nullptr;
    void (*gtk_combo_box_set_active)(GtkWidget* cb, gint idx) = nullptr;
    GtkWidget* (*gtk_progress_bar_new)() = nullptr;
    void (*gtk_progress_bar_set_fraction)(GtkWidget* pb, gdouble frac) = nullptr;
    void (*gtk_progress_bar_set_text)(GtkWidget* pb, const char* text) = nullptr;
    void (*gtk_progress_bar_set_show_text)(GtkWidget* pb, gboolean show) = nullptr;
    GtkWidget* (*gtk_entry_new)() = nullptr;
    const char* (*gtk_entry_get_text)(GtkWidget* entry) = nullptr;
    void (*gtk_entry_set_text)(GtkWidget* entry, const char* text) = nullptr;
    void (*gtk_entry_set_placeholder_text)(GtkWidget* entry, const char* text) = nullptr;

    // GDK
    GdkScreen* (*gdk_screen_get_default)() = nullptr;
    void (*gdk_cairo_set_source_pixbuf)(cairo_t* cr, const GdkPixbuf* pb, gdouble x, gdouble y) = nullptr;
    cairo_surface_t* (*gdk_cairo_surface_create_from_pixbuf)(const GdkPixbuf* pb, int scale, void* for_window) = nullptr;
    gboolean (*gdk_event_get_coords)(const GdkEvent* ev, gdouble* x, gdouble* y) = nullptr;
    gboolean (*gdk_event_get_button)(const GdkEvent* ev, guint* button) = nullptr;
    gboolean (*gdk_event_get_scroll_direction)(const GdkEvent* ev, int* dir) = nullptr;
    gboolean (*gdk_event_get_scroll_deltas)(const GdkEvent* ev, gdouble* dx, gdouble* dy) = nullptr;
    gboolean (*gdk_event_get_keyval)(const GdkEvent* ev, guint* keyval) = nullptr;

    // GdkPixbuf
    GdkPixbuf* (*gdk_pixbuf_new_from_file)(const char* filename, GError** err) = nullptr;
    int (*gdk_pixbuf_get_width)(const GdkPixbuf* pb) = nullptr;
    int (*gdk_pixbuf_get_height)(const GdkPixbuf* pb) = nullptr;

    // GObject / GLib
    gulong (*g_signal_connect_data)(gpointer inst, const char* sig, GCallback cb, gpointer data, GClosureNotify destroy, int flags) = nullptr;
    void (*g_object_unref)(gpointer obj) = nullptr;
    void (*g_error_free)(GError* err) = nullptr;
    guint (*g_log_set_handler)(const char* log_domain, int log_levels, GLogFunc log_func, gpointer user_data) = nullptr;
    void (*g_log_default_handler)(const char* log_domain, int log_level, const char* message, gpointer unused_data) = nullptr;

    // Cairo
    void (*cairo_save)(cairo_t* cr) = nullptr;
    void (*cairo_restore)(cairo_t* cr) = nullptr;
    void (*cairo_translate)(cairo_t* cr, double tx, double ty) = nullptr;
    void (*cairo_scale)(cairo_t* cr, double sx, double sy) = nullptr;
    void (*cairo_set_source_rgb)(cairo_t* cr, double r, double g, double b) = nullptr;
    void (*cairo_set_source_rgba)(cairo_t* cr, double r, double g, double b, double a) = nullptr;
    void (*cairo_set_source_surface)(cairo_t* cr, cairo_surface_t* surf, double x, double y) = nullptr;
    void (*cairo_surface_destroy)(cairo_surface_t* surf) = nullptr;
    cairo_pattern_t* (*cairo_get_source)(cairo_t* cr) = nullptr;
    void (*cairo_pattern_set_filter)(cairo_pattern_t* pat, int filter) = nullptr;
    void (*cairo_paint)(cairo_t* cr) = nullptr;
    void (*cairo_rectangle)(cairo_t* cr, double x, double y, double w, double h) = nullptr;
    void (*cairo_fill)(cairo_t* cr) = nullptr;
    void (*cairo_stroke)(cairo_t* cr) = nullptr;
    void (*cairo_fill_preserve)(cairo_t* cr) = nullptr;
    void (*cairo_arc)(cairo_t* cr, double xc, double yc, double r, double a1, double a2) = nullptr;
    void (*cairo_move_to)(cairo_t* cr, double x, double y) = nullptr;
    void (*cairo_line_to)(cairo_t* cr, double x, double y) = nullptr;
    void (*cairo_new_path)(cairo_t* cr) = nullptr;
    void (*cairo_close_path)(cairo_t* cr) = nullptr;
    void (*cairo_set_line_width)(cairo_t* cr, double w) = nullptr;
    void (*cairo_set_line_cap)(cairo_t* cr, int cap) = nullptr;
    void (*cairo_set_line_join)(cairo_t* cr, int join) = nullptr;
    void (*cairo_set_dash)(cairo_t* cr, const double* dashes, int num, double offset) = nullptr;
    void (*cairo_clip)(cairo_t* cr) = nullptr;

    // Pango / PangoCairo
    PangoFontDescription* (*pango_font_description_from_string)(const char* str) = nullptr;
    void (*pango_font_description_set_size)(PangoFontDescription* desc, gint size) = nullptr;
    void (*pango_font_description_free)(PangoFontDescription* desc) = nullptr;
    void (*pango_layout_set_font_description)(PangoLayout* layout, const PangoFontDescription* desc) = nullptr;
    void (*pango_layout_set_text)(PangoLayout* layout, const char* text, int length) = nullptr;
    void (*pango_layout_get_pixel_size)(PangoLayout* layout, int* w, int* h) = nullptr;
    PangoLayout* (*pango_cairo_create_layout)(cairo_t* cr) = nullptr;
    void (*pango_cairo_show_layout)(cairo_t* cr, PangoLayout* layout) = nullptr;
};

bool load_api(Api& api, const char** err_msg);

inline gulong connect_signal(const Api& api, gpointer inst, const char* sig, GCallback cb, gpointer data) {
    return api.g_signal_connect_data(inst, sig, cb, data, nullptr, 0);
}

} // namespace gtk3
