#pragma once

#include "gtk3_dyn.hpp"
#include "model.hpp"
#include "progress.hpp"

#include <array>
#include <filesystem>
#include <string>

namespace mistopis {

class MistopisApp {
public:
    MistopisApp(gtk3::Api api, std::string assets_dir);
    ~MistopisApp();

    bool init();
    void run();

private:
    struct MapSurface {
        gtk3::cairo_surface_t* surface = nullptr;
        int width = 0;
        int height = 0;
    };

    gtk3::Api api_;
    std::string assets_dir_;
    std::filesystem::path progress_path_;
    ProgressStore progress_;
    QuizEngine engine_;
    std::array<MapSurface, 3> maps_{};

    // Viewport state (map zoom & pan)
    double zoom_ = 1.0;
    double pan_x_ = 0.0;
    double pan_y_ = 0.0;

    // Mouse interaction state
    bool pointer_down_ = false;
    unsigned int pointer_btn_ = 0;
    double down_x_ = 0.0;
    double down_y_ = 0.0;
    double last_drag_x_ = 0.0;
    double last_drag_y_ = 0.0;
    bool is_dragging_ = false;
    double hover_x_ = -1.0;
    double hover_y_ = -1.0;
    bool has_hover_ = false;
    const GeoItem* hovered_study_item_ = nullptr;
    std::string study_query_;
    bool study_heatmap_ = false;

    bool updating_ui_ = false;

    // GTK widgets
    gtk3::GtkWidget* window_ = nullptr;
    gtk3::GtkWidget* canvas_ = nullptr;

    std::array<gtk3::GtkWidget*, 3> region_btns_{};
    std::array<gtk3::GtkWidget*, static_cast<size_t>(Category::Count)> cat_checks_{};

    gtk3::GtkWidget* mode_quiz_btn_ = nullptr;
    gtk3::GtkWidget* mode_reverse_btn_ = nullptr;
    gtk3::GtkWidget* mode_study_btn_ = nullptr;
    gtk3::GtkWidget* study_controls_box_ = nullptr;
    gtk3::GtkWidget* study_search_entry_ = nullptr;
    gtk3::GtkWidget* study_heatmap_chk_ = nullptr;

    gtk3::GtkWidget* diff_combo_ = nullptr;
    gtk3::GtkWidget* round_combo_ = nullptr;
    gtk3::GtkWidget* repeat_chk_ = nullptr;
    gtk3::GtkWidget* smart_chk_ = nullptr;

    gtk3::GtkWidget* prompt_banner_ = nullptr;
    gtk3::GtkWidget* prompt_title_lbl_ = nullptr;
    gtk3::GtkWidget* prompt_cat_lbl_ = nullptr;
    gtk3::GtkWidget* feedback_lbl_ = nullptr;
    gtk3::GtkWidget* next_btn_ = nullptr;

    gtk3::GtkWidget* choices_bar_ = nullptr;
    std::array<gtk3::GtkWidget*, 4> choice_btns_{};

    gtk3::GtkWidget* progress_bar_ = nullptr;
    gtk3::GtkWidget* stats_lbl_ = nullptr;
    gtk3::GtkWidget* mistakes_btn_ = nullptr;
    gtk3::GtkWidget* hint_btn_ = nullptr;
    gtk3::GtkWidget* skip_btn_ = nullptr;
    gtk3::GtkWidget* restart_btn_ = nullptr;
    gtk3::GtkWidget* zoom_lbl_ = nullptr;

    void apply_css();
    bool load_maps();
    void build_ui();
    const MapSurface& current_map() const;

    struct DrawRect {
        double x, y, w, h;
    };
    DrawRect compute_map_rect(int canvas_w, int canvas_h) const;
    bool widget_to_norm(double wx, double wy, double& u, double& v) const;
    void clamp_pan();
    void reset_view();
    void zoom_at(double factor, double anchor_x, double anchor_y);
    void center_on_item(const GeoItem& item, double target_zoom);

    void select_region(Region r);
    void select_mode(AppMode m);
    void on_filters_changed();
    void set_all_filters(bool enabled);
    void restart_quiz(bool only_mistakes);
    void record_last_answer();
    void refresh_ui();
    void update_study_hover_label();
    void update_category_labels();

    void draw_canvas(gtk3::cairo_t* cr);
    void draw_item_geometry(gtk3::cairo_t* cr, const GeoItem& item, const DrawRect& mr,
                            RGB col, double tol_mult, bool show_tol_ring, bool emphasize);
    void draw_label_pill(gtk3::cairo_t* cr, double cx, double cy, const std::string& text,
                         RGB bg, int canvas_w, int canvas_h, double font_pt = 11.5);
    void draw_pin(gtk3::cairo_t* cr, double x, double y, RGB fill, double radius);

    // GTK C callbacks
    static void cb_destroy(gtk3::GtkWidget*, void* data);
    static gtk3::gboolean cb_draw(gtk3::GtkWidget*, gtk3::cairo_t* cr, void* data);
    static gtk3::gboolean cb_button_press(gtk3::GtkWidget*, gtk3::GdkEvent* ev, void* data);
    static gtk3::gboolean cb_button_release(gtk3::GtkWidget*, gtk3::GdkEvent* ev, void* data);
    static gtk3::gboolean cb_motion(gtk3::GtkWidget*, gtk3::GdkEvent* ev, void* data);
    static gtk3::gboolean cb_leave(gtk3::GtkWidget*, gtk3::GdkEvent* ev, void* data);
    static gtk3::gboolean cb_scroll(gtk3::GtkWidget*, gtk3::GdkEvent* ev, void* data);
    static gtk3::gboolean cb_key_press(gtk3::GtkWidget*, gtk3::GdkEvent* ev, void* data);

    static void cb_region_clicked(gtk3::GtkWidget* w, void* data);
    static void cb_cat_toggled(gtk3::GtkWidget* w, void* data);
    static void cb_all_cats(gtk3::GtkWidget*, void* data);
    static void cb_no_cats(gtk3::GtkWidget*, void* data);
    static void cb_mode_quiz(gtk3::GtkWidget*, void* data);
    static void cb_mode_reverse(gtk3::GtkWidget*, void* data);
    static void cb_mode_study(gtk3::GtkWidget*, void* data);
    static void cb_search_changed(gtk3::GtkWidget*, void* data);
    static void cb_heatmap_toggled(gtk3::GtkWidget*, void* data);
    static void cb_diff_changed(gtk3::GtkWidget*, void* data);
    static void cb_round_changed(gtk3::GtkWidget*, void* data);
    static void cb_repeat_toggled(gtk3::GtkWidget*, void* data);
    static void cb_smart_toggled(gtk3::GtkWidget*, void* data);
    static void cb_restart(gtk3::GtkWidget*, void* data);
    static void cb_drill_mistakes(gtk3::GtkWidget*, void* data);
    static void cb_hint(gtk3::GtkWidget*, void* data);
    static void cb_skip(gtk3::GtkWidget*, void* data);
    static void cb_next(gtk3::GtkWidget*, void* data);
    static void cb_choice_clicked(gtk3::GtkWidget* w, void* data);
    static void cb_zoom_in(gtk3::GtkWidget*, void* data);
    static void cb_zoom_out(gtk3::GtkWidget*, void* data);
    static void cb_zoom_reset(gtk3::GtkWidget*, void* data);
};

} // namespace mistopis
