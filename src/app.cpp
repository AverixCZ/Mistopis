#include "app.hpp"
#include "data.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>

namespace mistopis {

namespace {

constexpr double kPi = 3.14159265358979323846;

std::string escape_markup(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (char c : s) {
        switch (c) {
            case '&':  out += "&amp;";  break;
            case '<':  out += "&lt;";   break;
            case '>':  out += "&gt;";   break;
            case '"':  out += "&quot;"; break;
            default:   out.push_back(c); break;
        }
    }
    return out;
}

// Accent- & case-folding helper for Czech UTF-8 search
std::string fold_czech(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            if (c >= 'A' && c <= 'Z') out.push_back(static_cast<char>(c - 'A' + 'a'));
            else out.push_back(static_cast<char>(c));
            i += 1;
        } else if (i + 1 < s.size()) {
            uint32_t cp = 0;
            size_t len = 1;
            if ((c & 0xE0) == 0xC0) {
                cp = ((c & 0x1F) << 6) | (static_cast<unsigned char>(s[i + 1]) & 0x3F);
                len = 2;
            } else if ((c & 0xF0) == 0xE0 && i + 2 < s.size()) {
                cp = ((c & 0x0F) << 12)
                   | ((static_cast<unsigned char>(s[i + 1]) & 0x3F) << 6)
                   | (static_cast<unsigned char>(s[i + 2]) & 0x3F);
                len = 3;
            }
            switch (cp) {
                case 0x00C1: case 0x00E1: case 0x00C4: case 0x00E4: case 0x00C3: case 0x00E3: out.push_back('a'); break;
                case 0x010C: case 0x010D: out.push_back('c'); break;
                case 0x010E: case 0x010F: out.push_back('d'); break;
                case 0x00C9: case 0x00E9: case 0x011A: case 0x011B: out.push_back('e'); break;
                case 0x00CD: case 0x00ED: out.push_back('i'); break;
                case 0x0147: case 0x0148: case 0x00D1: case 0x00F1: out.push_back('n'); break;
                case 0x00D3: case 0x00F3: case 0x00D4: case 0x00F4: case 0x00D6: case 0x00F6: case 0x00D8: case 0x00F8: out.push_back('o'); break;
                case 0x0158: case 0x0159: out.push_back('r'); break;
                case 0x0160: case 0x0161: out.push_back('s'); break;
                case 0x0164: case 0x0165: out.push_back('t'); break;
                case 0x00DA: case 0x00FA: case 0x016E: case 0x016F: case 0x00DC: case 0x00FC: out.push_back('u'); break;
                case 0x00DD: case 0x00FD: out.push_back('y'); break;
                case 0x017D: case 0x017E: out.push_back('z'); break;
                default:
                    for (size_t k = 0; k < len; ++k) out.push_back(s[i + k]);
                    break;
            }
            i += len;
        } else {
            out.push_back(s[i]);
            i += 1;
        }
    }
    return out;
}

bool matches_query(const std::string& name, const std::string& folded_query) {
    if (folded_query.empty()) return true;
    return fold_czech(name).find(folded_query) != std::string::npos;
}

} // namespace

MistopisApp::MistopisApp(gtk3::Api api, std::string assets_dir)
    : api_(api), assets_dir_(std::move(assets_dir)), progress_path_(ProgressStore::default_path()) {}

MistopisApp::~MistopisApp() {
    progress_.save(progress_path_);
    for (auto& m : maps_) {
        if (m.surface) {
            api_.cairo_surface_destroy(m.surface);
            m.surface = nullptr;
        }
    }
}

bool MistopisApp::init() {
    progress_.load(progress_path_);
    if (!load_maps()) {
        return false;
    }
    apply_css();
    build_ui();
    select_region(Region::CR);
    return true;
}

void MistopisApp::run() {
    api_.gtk_widget_show_all(window_);
    // Fix Bug 1: re-apply hidden widgets after gtk_widget_show_all
    update_category_labels();
    refresh_ui();
    api_.gtk_main();
}

void MistopisApp::apply_css() {
    const char* css = R"(
        window {
            background-color: #f1f5f9;
            font-family: "Segoe UI", "Noto Sans", "DejaVu Sans", sans-serif;
            font-size: 13.5px;
        }
        .sidebar {
            background-color: #1e293b;
            color: #f1f5f9;
            padding: 12px 14px;
        }
        .sidebar label {
            color: #f1f5f9;
        }
        .sidebar .section-title {
            color: #cbd5e1;
            font-weight: 700;
            font-size: 11.5px;
            letter-spacing: 0.6px;
            margin-top: 7px;
            margin-bottom: 2px;
        }
        .sidebar .app-title {
            color: #ffffff;
            font-weight: 800;
            font-size: 22px;
        }
        .sidebar .app-sub {
            color: #cbd5e1;
            font-size: 12px;
            margin-bottom: 4px;
        }
        .sidebar checkbutton {
            color: #f8fafc;
            padding: 2px 0px;
        }
        .sidebar checkbutton label {
            color: #f8fafc;
            font-size: 13.5px;
        }
        .sidebar button, .sidebar button.toggle {
            background-image: none;
            background-color: #334155;
            color: #f8fafc;
            border: 1px solid #475569;
            border-radius: 6px;
            padding: 6px 10px;
            font-weight: 600;
            font-size: 13.5px;
            text-shadow: none;
            box-shadow: none;
        }
        .sidebar button label, .sidebar combobox cellview {
            color: #f8fafc;
            font-size: 13.5px;
        }
        .sidebar button:hover, .sidebar button.toggle:hover {
            background-color: #475569;
            border-color: #64748b;
        }
        .sidebar button.toggle:checked, .sidebar button:checked {
            background-color: #2563eb;
            border-color: #60a5fa;
            color: #ffffff;
            font-weight: 700;
        }
        .sidebar button.toggle:checked:hover, .sidebar button:checked:hover {
            background-color: #1d4ed8;
            border-color: #93c5fd;
        }
        .sidebar button:disabled {
            opacity: 0.42;
        }
        .sidebar .danger-btn {
            background-color: #991b1b;
            border-color: #dc2626;
        }
        .sidebar .danger-btn:hover {
            background-color: #b91c1c;
        }
        .sidebar .primary-btn {
            background-color: #0f766e;
            border-color: #14b8a6;
        }
        .sidebar .primary-btn:hover {
            background-color: #0d9488;
        }
        .sidebar .hint-btn {
            background-color: #b45309;
            border-color: #f59e0b;
        }
        .sidebar .hint-btn:hover {
            background-color: #d97706;
        }
        .sidebar entry {
            background-image: none;
            background-color: #0f172a;
            color: #f8fafc;
            caret-color: #f8fafc;
            border: 1px solid #64748b;
            border-radius: 6px;
            padding: 6px 10px;
            font-size: 13.5px;
        }
        .sidebar entry:focus {
            border-color: #60a5fa;
        }
        .sidebar progressbar,
        .sidebar progressbar text {
            color: #f8fafc;
            font-weight: 700;
            font-size: 13px;
        }
        .sidebar progressbar trough {
            background-image: none;
            background-color: #1e293b;
            border: 1px solid #475569;
            border-radius: 6px;
            min-height: 16px;
        }
        .sidebar progressbar progress {
            background-image: none;
            background-color: #22c55e;
            border: none;
            border-radius: 5px;
            min-height: 16px;
        }
        .sidebar .stats-box {
            background-color: #0f172a;
            border: 1px solid #334155;
            border-radius: 8px;
            padding: 9px 11px;
        }
        .sidebar .stats-box label {
            color: #f1f5f9;
            font-size: 13px;
        }
        .prompt-banner {
            background-color: #ffffff;
            border-bottom: 2px solid #cbd5e1;
            padding: 11px 20px;
        }
        .prompt-banner.grade-ok {
            background-color: #ecfdf5;
            border-bottom-color: #10b981;
        }
        .prompt-banner.grade-close {
            background-color: #fffbeb;
            border-bottom-color: #f59e0b;
        }
        .prompt-banner.grade-wrong {
            background-color: #fef2f2;
            border-bottom-color: #ef4444;
        }
        .prompt-item {
            color: #0f172a;
            font-weight: 800;
            font-size: 25px;
        }
        .prompt-cat {
            color: #ffffff;
            font-weight: 700;
            font-size: 13px;
            border-radius: 12px;
            padding: 4px 12px;
            background-color: #334155;
        }
        .feedback-lbl {
            font-size: 14.5px;
            font-weight: 700;
            color: #1e293b;
        }
        .next-btn {
            background-image: none;
            background-color: #2563eb;
            color: #ffffff;
            border: none;
            border-radius: 8px;
            padding: 9px 20px;
            font-weight: 700;
            font-size: 14.5px;
            text-shadow: none;
            box-shadow: none;
        }
        .next-btn label {
            color: #ffffff;
        }
        .next-btn:hover {
            background-color: #1d4ed8;
        }
        .choices-bar {
            background-color: #f8fafc;
            border-bottom: 1px solid #cbd5e1;
            padding: 9px 18px;
        }
        .choice-btn {
            background-image: none;
            background-color: #ffffff;
            color: #0f172a;
            border: 2px solid #cbd5e1;
            border-radius: 8px;
            padding: 9px 14px;
            font-weight: 700;
            font-size: 14.5px;
            text-shadow: none;
            box-shadow: none;
        }
        .choice-btn label {
            color: #0f172a;
        }
        .choice-btn:hover {
            background-color: #eff6ff;
            border-color: #3b82f6;
        }
        .choice-btn.choice-correct,
        .choice-btn.choice-correct:disabled {
            background-color: #dcfce7;
            border-color: #16a34a;
            color: #14532d;
            opacity: 1.0;
        }
        .choice-btn.choice-correct label,
        .choice-btn.choice-correct:disabled label {
            color: #14532d;
        }
        .choice-btn.choice-wrong,
        .choice-btn.choice-wrong:disabled {
            background-color: #fee2e2;
            border-color: #dc2626;
            color: #7f1d1d;
            opacity: 1.0;
        }
        .choice-btn.choice-wrong label,
        .choice-btn.choice-wrong:disabled label {
            color: #7f1d1d;
        }
    )";

    auto* prov = api_.gtk_css_provider_new();
    api_.gtk_css_provider_load_from_data(prov, css, -1, nullptr);
    auto* screen = api_.gdk_screen_get_default();
    if (screen) {
        api_.gtk_style_context_add_provider_for_screen(
            screen,
            reinterpret_cast<gtk3::GtkStyleProvider*>(prov),
            gtk3::GTK_STYLE_PROVIDER_PRIORITY_APPLICATION
        );
    }
    api_.g_object_unref(prov);
}

bool MistopisApp::load_maps() {
    namespace fs = std::filesystem;
    for (int i = 0; i < 3; ++i) {
        Region r = static_cast<Region>(i);
        fs::path p = fs::path(assets_dir_) / "maps" / region_map_filename(r);
        gtk3::GError* err = nullptr;
        const std::string path_str = p.string();
        gtk3::GdkPixbuf* pb = api_.gdk_pixbuf_new_from_file(path_str.c_str(), &err);
        if (!pb) {
            std::cerr << "Chyba při načítání mapy " << p << ": "
                      << (err && err->message ? err->message : "neznámá chyba") << "\n";
            if (err) api_.g_error_free(err);
            return false;
        }
        maps_[i].width = api_.gdk_pixbuf_get_width(pb);
        maps_[i].height = api_.gdk_pixbuf_get_height(pb);
        maps_[i].surface = api_.gdk_cairo_surface_create_from_pixbuf(pb, 1, nullptr);
        api_.g_object_unref(pb);
        if (!maps_[i].surface) {
            std::cerr << "Chyba při vytváření Cairo surface pro " << p << "\n";
            return false;
        }
    }
    return true;
}

void MistopisApp::build_ui() {
    window_ = api_.gtk_window_new(gtk3::GTK_WINDOW_TOPLEVEL);
    api_.gtk_window_set_title(window_, "Místopis — Procvičování slepé mapy (ČR, Evropa, Svět)");
    api_.gtk_window_set_default_size(window_, 1460, 900);
    api_.gtk_widget_add_events(window_, gtk3::GDK_KEY_PRESS_MASK);
    gtk3::connect_signal(api_, window_, "destroy", reinterpret_cast<gtk3::GCallback>(cb_destroy), this);
    gtk3::connect_signal(api_, window_, "key-press-event", reinterpret_cast<gtk3::GCallback>(cb_key_press), this);

    auto* root = api_.gtk_box_new(gtk3::GTK_ORIENTATION_HORIZONTAL, 0);
    api_.gtk_container_add(window_, root);

    // ===== LEFT SIDEBAR =====
    auto* side_scroll = api_.gtk_scrolled_window_new(nullptr, nullptr);
    api_.gtk_scrolled_window_set_policy(side_scroll, gtk3::GTK_POLICY_NEVER, gtk3::GTK_POLICY_AUTOMATIC);
    api_.gtk_widget_set_size_request(side_scroll, 340, -1);
    api_.gtk_box_pack_start(root, side_scroll, 0, 1, 0);

    auto* sidebar = api_.gtk_box_new(gtk3::GTK_ORIENTATION_VERTICAL, 5);
    api_.gtk_style_context_add_class(api_.gtk_widget_get_style_context(sidebar), "sidebar");
    api_.gtk_container_add(side_scroll, sidebar);

    auto add_section = [&](const char* title) {
        auto* lbl = api_.gtk_label_new(title);
        api_.gtk_label_set_xalign(lbl, 0.0f);
        api_.gtk_style_context_add_class(api_.gtk_widget_get_style_context(lbl), "section-title");
        api_.gtk_box_pack_start(sidebar, lbl, 0, 0, 0);
    };

    auto* app_title = api_.gtk_label_new("Místopis");
    api_.gtk_label_set_xalign(app_title, 0.0f);
    api_.gtk_style_context_add_class(api_.gtk_widget_get_style_context(app_title), "app-title");
    api_.gtk_box_pack_start(sidebar, app_title, 0, 0, 0);

    auto* app_sub = api_.gtk_label_new("Interaktivní slepá mapa • 1 189 pojmů");
    api_.gtk_label_set_xalign(app_sub, 0.0f);
    api_.gtk_style_context_add_class(api_.gtk_widget_get_style_context(app_sub), "app-sub");
    api_.gtk_box_pack_start(sidebar, app_sub, 0, 0, 0);

    // 1. Region switcher
    add_section("ČÁST (MAPA)");
    const char* reg_labels[3] = {"Česká republika", "Evropa", "Svět"};
    for (int i = 0; i < 3; ++i) {
        region_btns_[i] = api_.gtk_toggle_button_new_with_label(reg_labels[i]);
        api_.gtk_box_pack_start(sidebar, region_btns_[i], 0, 1, 0);
        gtk3::connect_signal(api_, region_btns_[i], "clicked",
                             reinterpret_cast<gtk3::GCallback>(cb_region_clicked), this);
    }

    // 2. Category filters
    add_section("FILTRY KATEGORIÍ");
    auto* cat_quick = api_.gtk_box_new(gtk3::GTK_ORIENTATION_HORIZONTAL, 6);
    auto* btn_all = api_.gtk_button_new_with_label("Vybrat vše");
    auto* btn_none = api_.gtk_button_new_with_label("Zrušit vše");
    gtk3::connect_signal(api_, btn_all, "clicked", reinterpret_cast<gtk3::GCallback>(cb_all_cats), this);
    gtk3::connect_signal(api_, btn_none, "clicked", reinterpret_cast<gtk3::GCallback>(cb_no_cats), this);
    api_.gtk_box_pack_start(cat_quick, btn_all, 1, 1, 0);
    api_.gtk_box_pack_start(cat_quick, btn_none, 1, 1, 0);
    api_.gtk_box_pack_start(sidebar, cat_quick, 0, 1, 0);

    for (size_t i = 0; i < static_cast<size_t>(Category::Count); ++i) {
        cat_checks_[i] = api_.gtk_check_button_new_with_label(category_name(static_cast<Category>(i)));
        api_.gtk_toggle_button_set_active(cat_checks_[i], 1);
        api_.gtk_box_pack_start(sidebar, cat_checks_[i], 0, 1, 0);
        gtk3::connect_signal(api_, cat_checks_[i], "toggled",
                             reinterpret_cast<gtk3::GCallback>(cb_cat_toggled), this);
    }

    // 3. Mode switcher (3 modes: Kvíz, Poznej 1-4, Učení)
    add_section("REŽIM");
    auto* mode_row = api_.gtk_box_new(gtk3::GTK_ORIENTATION_HORIZONTAL, 4);
    mode_quiz_btn_ = api_.gtk_toggle_button_new_with_label("Kvíz");
    mode_reverse_btn_ = api_.gtk_toggle_button_new_with_label("Poznej (1–4)");
    mode_study_btn_ = api_.gtk_toggle_button_new_with_label("Učení");
    api_.gtk_toggle_button_set_active(mode_quiz_btn_, 1);
    gtk3::connect_signal(api_, mode_quiz_btn_, "clicked", reinterpret_cast<gtk3::GCallback>(cb_mode_quiz), this);
    gtk3::connect_signal(api_, mode_reverse_btn_, "clicked", reinterpret_cast<gtk3::GCallback>(cb_mode_reverse), this);
    gtk3::connect_signal(api_, mode_study_btn_, "clicked", reinterpret_cast<gtk3::GCallback>(cb_mode_study), this);
    api_.gtk_box_pack_start(mode_row, mode_quiz_btn_, 1, 1, 0);
    api_.gtk_box_pack_start(mode_row, mode_reverse_btn_, 1, 1, 0);
    api_.gtk_box_pack_start(mode_row, mode_study_btn_, 1, 1, 0);
    api_.gtk_box_pack_start(sidebar, mode_row, 0, 1, 0);

    // Study controls (search + mastery heatmap)
    study_controls_box_ = api_.gtk_box_new(gtk3::GTK_ORIENTATION_VERTICAL, 4);
    study_search_entry_ = api_.gtk_entry_new();
    api_.gtk_entry_set_placeholder_text(study_search_entry_, "Hledat pojem na mapě...");
    gtk3::connect_signal(api_, study_search_entry_, "changed",
                         reinterpret_cast<gtk3::GCallback>(cb_search_changed), this);
    api_.gtk_box_pack_start(study_controls_box_, study_search_entry_, 0, 1, 0);

    study_heatmap_chk_ = api_.gtk_check_button_new_with_label("Heatmapa zvládnutí (zel/žl/červ)");
    gtk3::connect_signal(api_, study_heatmap_chk_, "toggled",
                         reinterpret_cast<gtk3::GCallback>(cb_heatmap_toggled), this);
    api_.gtk_box_pack_start(study_controls_box_, study_heatmap_chk_, 0, 1, 0);
    api_.gtk_box_pack_start(sidebar, study_controls_box_, 0, 1, 0);

    // 4. Learning settings (Round size, Leitner repeat, Smart order, Tolerance)
    add_section("NASTAVENÍ UČENÍ");
    round_combo_ = api_.gtk_combo_box_text_new();
    api_.gtk_combo_box_text_append_text(round_combo_, "Délka kola: Všechny pojmy");
    api_.gtk_combo_box_text_append_text(round_combo_, "Mikro-sada: 10 pojmů");
    api_.gtk_combo_box_text_append_text(round_combo_, "Mikro-sada: 20 pojmů");
    api_.gtk_combo_box_text_append_text(round_combo_, "Mikro-sada: 50 pojmů");
    api_.gtk_combo_box_set_active(round_combo_, 0);
    gtk3::connect_signal(api_, round_combo_, "changed",
                         reinterpret_cast<gtk3::GCallback>(cb_round_changed), this);
    api_.gtk_box_pack_start(sidebar, round_combo_, 0, 1, 0);

    diff_combo_ = api_.gtk_combo_box_text_new();
    api_.gtk_combo_box_text_append_text(diff_combo_, "Tolerance: Přísná");
    api_.gtk_combo_box_text_append_text(diff_combo_, "Tolerance: Normální");
    api_.gtk_combo_box_text_append_text(diff_combo_, "Tolerance: Volná");
    api_.gtk_combo_box_set_active(diff_combo_, 1);
    gtk3::connect_signal(api_, diff_combo_, "changed",
                         reinterpret_cast<gtk3::GCallback>(cb_diff_changed), this);
    api_.gtk_box_pack_start(sidebar, diff_combo_, 0, 1, 0);

    repeat_chk_ = api_.gtk_check_button_new_with_label("Opakovat chyby v kole (Leitner)");
    api_.gtk_toggle_button_set_active(repeat_chk_, 1);
    gtk3::connect_signal(api_, repeat_chk_, "toggled",
                         reinterpret_cast<gtk3::GCallback>(cb_repeat_toggled), this);
    api_.gtk_box_pack_start(sidebar, repeat_chk_, 0, 1, 0);

    smart_chk_ = api_.gtk_check_button_new_with_label("Chytré pořadí (slabé a nové dřív)");
    api_.gtk_toggle_button_set_active(smart_chk_, 1);
    gtk3::connect_signal(api_, smart_chk_, "toggled",
                         reinterpret_cast<gtk3::GCallback>(cb_smart_toggled), this);
    api_.gtk_box_pack_start(sidebar, smart_chk_, 0, 1, 0);

    // 5. Statistics
    add_section("STATISTIKY A POKROK");
    auto* stats_box = api_.gtk_box_new(gtk3::GTK_ORIENTATION_VERTICAL, 5);
    api_.gtk_style_context_add_class(api_.gtk_widget_get_style_context(stats_box), "stats-box");
    progress_bar_ = api_.gtk_progress_bar_new();
    api_.gtk_progress_bar_set_show_text(progress_bar_, 1);
    api_.gtk_box_pack_start(stats_box, progress_bar_, 0, 1, 0);

    stats_lbl_ = api_.gtk_label_new("");
    api_.gtk_label_set_xalign(stats_lbl_, 0.0f);
    api_.gtk_label_set_line_wrap(stats_lbl_, 1);
    api_.gtk_box_pack_start(stats_box, stats_lbl_, 0, 1, 0);
    api_.gtk_box_pack_start(sidebar, stats_box, 0, 1, 0);

    // 6. Actions
    add_section("OVLÁDÁNÍ");
    auto* help_row = api_.gtk_box_new(gtk3::GTK_ORIENTATION_HORIZONTAL, 6);
    hint_btn_ = api_.gtk_button_new_with_label("Nápověda (H)");
    api_.gtk_style_context_add_class(api_.gtk_widget_get_style_context(hint_btn_), "hint-btn");
    gtk3::connect_signal(api_, hint_btn_, "clicked", reinterpret_cast<gtk3::GCallback>(cb_hint), this);
    skip_btn_ = api_.gtk_button_new_with_label("Ukázat (N)");
    gtk3::connect_signal(api_, skip_btn_, "clicked", reinterpret_cast<gtk3::GCallback>(cb_skip), this);
    api_.gtk_box_pack_start(help_row, hint_btn_, 1, 1, 0);
    api_.gtk_box_pack_start(help_row, skip_btn_, 1, 1, 0);
    api_.gtk_box_pack_start(sidebar, help_row, 0, 1, 0);

    restart_btn_ = api_.gtk_button_new_with_label("Nový test (zamíchat)");
    api_.gtk_style_context_add_class(api_.gtk_widget_get_style_context(restart_btn_), "primary-btn");
    gtk3::connect_signal(api_, restart_btn_, "clicked", reinterpret_cast<gtk3::GCallback>(cb_restart), this);
    api_.gtk_box_pack_start(sidebar, restart_btn_, 0, 1, 0);

    mistakes_btn_ = api_.gtk_button_new_with_label("Procvičit chyby (0)");
    api_.gtk_style_context_add_class(api_.gtk_widget_get_style_context(mistakes_btn_), "danger-btn");
    gtk3::connect_signal(api_, mistakes_btn_, "clicked", reinterpret_cast<gtk3::GCallback>(cb_drill_mistakes), this);
    api_.gtk_box_pack_start(sidebar, mistakes_btn_, 0, 1, 0);

    // 7. Zoom bar
    add_section("PŘIBLÍŽENÍ MAPY");
    auto* zoom_row = api_.gtk_box_new(gtk3::GTK_ORIENTATION_HORIZONTAL, 6);
    auto* btn_zout = api_.gtk_button_new_with_label("−");
    zoom_lbl_ = api_.gtk_button_new_with_label("100 %");
    auto* btn_zin = api_.gtk_button_new_with_label("+");
    gtk3::connect_signal(api_, btn_zout, "clicked", reinterpret_cast<gtk3::GCallback>(cb_zoom_out), this);
    gtk3::connect_signal(api_, zoom_lbl_, "clicked", reinterpret_cast<gtk3::GCallback>(cb_zoom_reset), this);
    gtk3::connect_signal(api_, btn_zin, "clicked", reinterpret_cast<gtk3::GCallback>(cb_zoom_in), this);
    api_.gtk_widget_set_tooltip_text(zoom_lbl_, "Resetovat pohled (R)");
    api_.gtk_box_pack_start(zoom_row, btn_zout, 1, 1, 0);
    api_.gtk_box_pack_start(zoom_row, zoom_lbl_, 2, 1, 0);
    api_.gtk_box_pack_start(zoom_row, btn_zin, 1, 1, 0);
    api_.gtk_box_pack_start(sidebar, zoom_row, 0, 1, 0);

    auto* hint_lbl = api_.gtk_label_new("Kolečko = zoom • Tažení = posun\nH = nápověda • 1–4 = volba • Mezerník = další");
    api_.gtk_label_set_xalign(hint_lbl, 0.0f);
    api_.gtk_style_context_add_class(api_.gtk_widget_get_style_context(hint_lbl), "app-sub");
    api_.gtk_box_pack_end(sidebar, hint_lbl, 0, 0, 3);

    // ===== RIGHT MAIN AREA =====
    auto* main_col = api_.gtk_box_new(gtk3::GTK_ORIENTATION_VERTICAL, 0);
    api_.gtk_box_pack_start(root, main_col, 1, 1, 0);

    // Top Prompt Banner
    prompt_banner_ = api_.gtk_box_new(gtk3::GTK_ORIENTATION_HORIZONTAL, 14);
    api_.gtk_style_context_add_class(api_.gtk_widget_get_style_context(prompt_banner_), "prompt-banner");
    api_.gtk_box_pack_start(main_col, prompt_banner_, 0, 1, 0);

    auto* prompt_left = api_.gtk_box_new(gtk3::GTK_ORIENTATION_VERTICAL, 2);
    auto* prompt_top_row = api_.gtk_box_new(gtk3::GTK_ORIENTATION_HORIZONTAL, 10);

    prompt_title_lbl_ = api_.gtk_label_new("");
    api_.gtk_label_set_xalign(prompt_title_lbl_, 0.0f);
    api_.gtk_style_context_add_class(api_.gtk_widget_get_style_context(prompt_title_lbl_), "prompt-item");
    api_.gtk_box_pack_start(prompt_top_row, prompt_title_lbl_, 0, 0, 0);

    prompt_cat_lbl_ = api_.gtk_label_new("");
    api_.gtk_style_context_add_class(api_.gtk_widget_get_style_context(prompt_cat_lbl_), "prompt-cat");
    api_.gtk_box_pack_start(prompt_top_row, prompt_cat_lbl_, 0, 0, 0);

    api_.gtk_box_pack_start(prompt_left, prompt_top_row, 0, 0, 0);

    feedback_lbl_ = api_.gtk_label_new("");
    api_.gtk_label_set_xalign(feedback_lbl_, 0.0f);
    api_.gtk_style_context_add_class(api_.gtk_widget_get_style_context(feedback_lbl_), "feedback-lbl");
    api_.gtk_box_pack_start(prompt_left, feedback_lbl_, 0, 0, 0);

    api_.gtk_box_pack_start(prompt_banner_, prompt_left, 1, 1, 0);

    next_btn_ = api_.gtk_button_new_with_label("Další pojem  →");
    api_.gtk_style_context_add_class(api_.gtk_widget_get_style_context(next_btn_), "next-btn");
    gtk3::connect_signal(api_, next_btn_, "clicked", reinterpret_cast<gtk3::GCallback>(cb_next), this);
    api_.gtk_box_pack_end(prompt_banner_, next_btn_, 0, 0, 0);

    // Reverse Quiz 4-Choice Bar
    choices_bar_ = api_.gtk_box_new(gtk3::GTK_ORIENTATION_HORIZONTAL, 10);
    api_.gtk_style_context_add_class(api_.gtk_widget_get_style_context(choices_bar_), "choices-bar");
    for (size_t i = 0; i < 4; ++i) {
        choice_btns_[i] = api_.gtk_button_new_with_label("");
        api_.gtk_style_context_add_class(api_.gtk_widget_get_style_context(choice_btns_[i]), "choice-btn");
        gtk3::connect_signal(api_, choice_btns_[i], "clicked",
                             reinterpret_cast<gtk3::GCallback>(cb_choice_clicked), this);
        api_.gtk_box_pack_start(choices_bar_, choice_btns_[i], 1, 1, 0);
    }
    api_.gtk_box_pack_start(main_col, choices_bar_, 0, 1, 0);

    // Interactive Map Canvas
    canvas_ = api_.gtk_drawing_area_new();
    api_.gtk_widget_set_hexpand(canvas_, 1);
    api_.gtk_widget_set_vexpand(canvas_, 1);
    api_.gtk_widget_set_can_focus(canvas_, 1);
    api_.gtk_widget_add_events(
        canvas_,
        gtk3::GDK_BUTTON_PRESS_MASK |
        gtk3::GDK_BUTTON_RELEASE_MASK |
        gtk3::GDK_POINTER_MOTION_MASK |
        gtk3::GDK_LEAVE_NOTIFY_MASK |
        gtk3::GDK_SCROLL_MASK |
        gtk3::GDK_SMOOTH_SCROLL_MASK
    );

    gtk3::connect_signal(api_, canvas_, "draw", reinterpret_cast<gtk3::GCallback>(cb_draw), this);
    gtk3::connect_signal(api_, canvas_, "button-press-event", reinterpret_cast<gtk3::GCallback>(cb_button_press), this);
    gtk3::connect_signal(api_, canvas_, "button-release-event", reinterpret_cast<gtk3::GCallback>(cb_button_release), this);
    gtk3::connect_signal(api_, canvas_, "motion-notify-event", reinterpret_cast<gtk3::GCallback>(cb_motion), this);
    gtk3::connect_signal(api_, canvas_, "leave-notify-event", reinterpret_cast<gtk3::GCallback>(cb_leave), this);
    gtk3::connect_signal(api_, canvas_, "scroll-event", reinterpret_cast<gtk3::GCallback>(cb_scroll), this);

    api_.gtk_box_pack_start(main_col, canvas_, 1, 1, 0);
}

const MistopisApp::MapSurface& MistopisApp::current_map() const {
    return maps_[static_cast<size_t>(engine_.region)];
}

MistopisApp::DrawRect MistopisApp::compute_map_rect(int canvas_w, int canvas_h) const {
    const auto& m = current_map();
    if (m.width <= 0 || m.height <= 0 || canvas_w <= 0 || canvas_h <= 0) {
        return {0, 0, 1, 1};
    }
    const double pad = 12.0;
    const double avail_w = std::max(10.0, canvas_w - 2.0 * pad);
    const double avail_h = std::max(10.0, canvas_h - 2.0 * pad);
    const double base_scale = std::min(avail_w / m.width, avail_h / m.height);
    const double w = m.width * base_scale * zoom_;
    const double h = m.height * base_scale * zoom_;
    const double x = (canvas_w - w) * 0.5 + pan_x_;
    const double y = (canvas_h - h) * 0.5 + pan_y_;
    return {x, y, w, h};
}

bool MistopisApp::widget_to_norm(double wx, double wy, double& u, double& v) const {
    int cw = api_.gtk_widget_get_allocated_width(canvas_);
    int ch = api_.gtk_widget_get_allocated_height(canvas_);
    DrawRect r = compute_map_rect(cw, ch);
    u = (wx - r.x) / r.w;
    v = (wy - r.y) / r.h;
    return u >= 0.0 && u <= 1.0 && v >= 0.0 && v <= 1.0;
}

void MistopisApp::clamp_pan() {
    if (!canvas_) return;
    int cw = api_.gtk_widget_get_allocated_width(canvas_);
    int ch = api_.gtk_widget_get_allocated_height(canvas_);
    DrawRect r = compute_map_rect(cw, ch);
    double max_px = std::max(0.0, (r.w - cw) * 0.5 + 80.0);
    double max_py = std::max(0.0, (r.h - ch) * 0.5 + 80.0);
    if (zoom_ <= 1.01) {
        pan_x_ = 0.0;
        pan_y_ = 0.0;
    } else {
        pan_x_ = std::clamp(pan_x_, -max_px, max_px);
        pan_y_ = std::clamp(pan_y_, -max_py, max_py);
    }
}

void MistopisApp::reset_view() {
    zoom_ = 1.0;
    pan_x_ = 0.0;
    pan_y_ = 0.0;
    if (zoom_lbl_) api_.gtk_button_set_label(zoom_lbl_, "100 %");
    if (canvas_) api_.gtk_widget_queue_draw(canvas_);
}

void MistopisApp::zoom_at(double factor, double anchor_x, double anchor_y) {
    int cw = api_.gtk_widget_get_allocated_width(canvas_);
    int ch = api_.gtk_widget_get_allocated_height(canvas_);
    DrawRect before = compute_map_rect(cw, ch);
    double u = (anchor_x - before.x) / before.w;
    double v = (anchor_y - before.y) / before.h;

    zoom_ = std::clamp(zoom_ * factor, 1.0, 8.0);
    DrawRect after = compute_map_rect(cw, ch);
    double new_ax = after.x + u * after.w;
    double new_ay = after.y + v * after.h;
    pan_x_ += (anchor_x - new_ax);
    pan_y_ += (anchor_y - new_ay);
    clamp_pan();

    char buf[32];
    std::snprintf(buf, sizeof(buf), "%d %%", static_cast<int>(std::round(zoom_ * 100.0)));
    api_.gtk_button_set_label(zoom_lbl_, buf);
    api_.gtk_widget_queue_draw(canvas_);
}

void MistopisApp::center_on_item(const GeoItem& item, double target_zoom) {
    if (!canvas_) return;
    int cw = api_.gtk_widget_get_allocated_width(canvas_);
    int ch = api_.gtk_widget_get_allocated_height(canvas_);
    if (cw <= 20 || ch <= 20) return;

    zoom_ = std::clamp(target_zoom, 1.0, 6.0);
    pan_x_ = 0.0;
    pan_y_ = 0.0;
    DrawRect r = compute_map_rect(cw, ch);
    GeoPoint pt = item.anchor_point();
    double px = r.x + pt.u * r.w;
    double py = r.y + pt.v * r.h;
    pan_x_ = cw * 0.5 - px;
    pan_y_ = ch * 0.5 - py;
    clamp_pan();

    char buf[32];
    std::snprintf(buf, sizeof(buf), "%d %%", static_cast<int>(std::round(zoom_ * 100.0)));
    api_.gtk_button_set_label(zoom_lbl_, buf);
}

void MistopisApp::select_region(Region r) {
    engine_.region = r;
    updating_ui_ = true;
    for (int i = 0; i < 3; ++i) {
        api_.gtk_toggle_button_set_active(region_btns_[i], i == static_cast<int>(r) ? 1 : 0);
    }
    updating_ui_ = false;
    reset_view();
    hovered_study_item_ = nullptr;
    update_category_labels();
    restart_quiz(false);
}

void MistopisApp::select_mode(AppMode m) {
    engine_.mode = m;
    updating_ui_ = true;
    api_.gtk_toggle_button_set_active(mode_quiz_btn_, m == AppMode::Quiz ? 1 : 0);
    api_.gtk_toggle_button_set_active(mode_reverse_btn_, m == AppMode::ReverseQuiz ? 1 : 0);
    api_.gtk_toggle_button_set_active(mode_study_btn_, m == AppMode::Study ? 1 : 0);
    updating_ui_ = false;
    hovered_study_item_ = nullptr;
    if (m == AppMode::ReverseQuiz && !engine_.awaiting_next && !engine_.finished) {
        engine_.prepare_choices();
    }
    refresh_ui();
}

void MistopisApp::on_filters_changed() {
    for (size_t i = 0; i < static_cast<size_t>(Category::Count); ++i) {
        engine_.filters[i] = api_.gtk_toggle_button_get_active(cat_checks_[i]) != 0;
    }
    hovered_study_item_ = nullptr;
    restart_quiz(false);
}

void MistopisApp::set_all_filters(bool enabled) {
    updating_ui_ = true;
    for (size_t i = 0; i < static_cast<size_t>(Category::Count); ++i) {
        engine_.filters[i] = enabled;
        api_.gtk_toggle_button_set_active(cat_checks_[i], enabled ? 1 : 0);
    }
    updating_ui_ = false;
    hovered_study_item_ = nullptr;
    restart_quiz(false);
}

void MistopisApp::restart_quiz(bool only_mistakes) {
    Region reg = engine_.region;
    auto prio = [this, reg](const GeoItem& item) {
        return progress_.priority_score(reg, item.category, item.name);
    };
    engine_.rebuild_pool(get_items(reg), only_mistakes, prio);
    refresh_ui();
}

void MistopisApp::record_last_answer() {
    const GeoItem* item = engine_.current_item();
    if (!item) return;
    bool ok = (engine_.last_grade == AnswerGrade::Correct);
    progress_.record(engine_.region, item->category, item->name, ok, engine_.hint_active);
    progress_.save(progress_path_);
}

void MistopisApp::update_category_labels() {
    std::array<int, static_cast<size_t>(Category::Count)> counts{};
    for (const auto& item : get_items(engine_.region)) {
        counts[static_cast<size_t>(item.category)]++;
    }
    for (size_t i = 0; i < static_cast<size_t>(Category::Count); ++i) {
        Category c = static_cast<Category>(i);
        std::string txt = std::string(category_name(c)) + " (" + std::to_string(counts[i]) + ")";
        api_.gtk_button_set_label(cat_checks_[i], txt.c_str());
        if (counts[i] == 0) {
            api_.gtk_widget_hide(cat_checks_[i]);
        } else {
            api_.gtk_widget_show(cat_checks_[i]);
        }
    }
}

void MistopisApp::update_study_hover_label() {
    if (hovered_study_item_) {
        const ItemProgress* p = progress_.get(engine_.region, hovered_study_item_->category, hovered_study_item_->name);
        std::string fb = "Vybráno: " + hovered_study_item_->name + " (" +
                         category_name(hovered_study_item_->category) + ")";
        if (p && p->total() > 0) {
            fb += "  •  Úspěšnost: " + std::to_string(p->correct) + "/" + std::to_string(p->total());
        }
        api_.gtk_label_set_text(feedback_lbl_, fb.c_str());
    } else {
        api_.gtk_label_set_text(feedback_lbl_, "Najeď myší na libovolný bod nebo řeku pro zobrazení názvu.");
    }
}

void MistopisApp::refresh_ui() {
    // Toggle Study controls visibility
    if (engine_.mode == AppMode::Study) {
        api_.gtk_widget_show(study_controls_box_);
    } else {
        api_.gtk_widget_hide(study_controls_box_);
    }

    // Banner styling
    auto* bctx = api_.gtk_widget_get_style_context(prompt_banner_);
    api_.gtk_style_context_remove_class(bctx, "grade-ok");
    api_.gtk_style_context_remove_class(bctx, "grade-close");
    api_.gtk_style_context_remove_class(bctx, "grade-wrong");

    // Default: hide choices bar unless in ReverseQuiz with active question
    bool show_choices = false;

    if (engine_.mode == AppMode::Study) {
        int visible = 0;
        std::string fq = fold_czech(study_query_);
        for (const auto* it : engine_.pool) {
            if (matches_query(it->name, fq)) visible++;
        }
        std::string title = std::string("Režim učení — ") + region_name(engine_.region);
        api_.gtk_label_set_text(prompt_title_lbl_, title.c_str());
        api_.gtk_label_set_text(prompt_cat_lbl_, (std::to_string(visible) + " pojmů").c_str());
        api_.gtk_widget_show(prompt_cat_lbl_);
        update_study_hover_label();
        api_.gtk_widget_hide(next_btn_);
        api_.gtk_widget_set_sensitive(skip_btn_, 0);
        api_.gtk_widget_set_sensitive(hint_btn_, 0);
    } else if (engine_.queue.empty()) {
        api_.gtk_label_set_text(prompt_title_lbl_, "Vyber alespoň jednu kategorii vlevo");
        api_.gtk_widget_hide(prompt_cat_lbl_);
        api_.gtk_label_set_text(feedback_lbl_, "Žádné pojmy neodpovídají aktuálním filtrům.");
        api_.gtk_widget_hide(next_btn_);
        api_.gtk_widget_set_sensitive(skip_btn_, 0);
        api_.gtk_widget_set_sensitive(hint_btn_, 0);
    } else if (engine_.finished) {
        std::ostringstream oss;
        oss << "Test dokončen! Úspěšnost " << std::fixed << std::setprecision(1) << engine_.accuracy_pct()
            << " % (" << engine_.correct_count << " / " << engine_.total_answered << ")";
        api_.gtk_label_set_text(prompt_title_lbl_, oss.str().c_str());
        api_.gtk_widget_hide(prompt_cat_lbl_);
        if (!engine_.mistakes.empty()) {
            std::string fb = "Máš " + std::to_string(engine_.mistakes.size()) +
                             " chyb — klikni vlevo na „Procvičit chyby“ nebo „Nový test“.";
            api_.gtk_label_set_text(feedback_lbl_, fb.c_str());
            api_.gtk_style_context_add_class(bctx, "grade-close");
        } else {
            api_.gtk_label_set_text(feedback_lbl_, "Perfektní výkon bez jediné chyby!");
            api_.gtk_style_context_add_class(bctx, "grade-ok");
        }
        api_.gtk_widget_hide(next_btn_);
        api_.gtk_widget_set_sensitive(skip_btn_, 0);
        api_.gtk_widget_set_sensitive(hint_btn_, 0);
    } else {
        const GeoItem* item = engine_.current_item();
        if (item) {
            std::string cat_markup = "<span foreground=\"#ffffff\">" +
                                     escape_markup(category_name(item->category)) + "</span>";
            api_.gtk_label_set_markup(prompt_cat_lbl_, cat_markup.c_str());
            api_.gtk_widget_show(prompt_cat_lbl_);
        }

        if (engine_.mode == AppMode::ReverseQuiz) {
            show_choices = true;
            if (!engine_.awaiting_next) {
                api_.gtk_label_set_text(prompt_title_lbl_, "Co je zvýrazněno na mapě?");
                api_.gtk_label_set_text(feedback_lbl_, "Vyber správnou odpověď níže nebo stiskni klávesu 1–4");
                api_.gtk_widget_hide(next_btn_);
                api_.gtk_widget_set_sensitive(skip_btn_, 1);
                api_.gtk_widget_set_sensitive(hint_btn_, 0);
            } else {
                api_.gtk_label_set_text(prompt_title_lbl_, item ? item->name.c_str() : "");
                if (engine_.last_grade == AnswerGrade::Correct) {
                    api_.gtk_style_context_add_class(bctx, "grade-ok");
                    api_.gtk_label_set_text(feedback_lbl_, "✓ Správně! — stiskni Mezerník nebo klikni na mapu pro další");
                } else if (engine_.last_grade == AnswerGrade::Skipped) {
                    api_.gtk_style_context_add_class(bctx, "grade-close");
                    api_.gtk_label_set_text(feedback_lbl_, "→ Přeskočeno — správná odpověď je zvýrazněna zeleně");
                } else {
                    api_.gtk_style_context_add_class(bctx, "grade-wrong");
                    api_.gtk_label_set_text(feedback_lbl_, "✗ Špatně — pojem se zařadil k zopakování");
                }
                api_.gtk_widget_show(next_btn_);
                api_.gtk_widget_set_sensitive(skip_btn_, 0);
                api_.gtk_widget_set_sensitive(hint_btn_, 0);
            }

            for (size_t i = 0; i < 4; ++i) {
                auto* ctx = api_.gtk_widget_get_style_context(choice_btns_[i]);
                api_.gtk_style_context_remove_class(ctx, "choice-correct");
                api_.gtk_style_context_remove_class(ctx, "choice-wrong");
                if (i < engine_.choices.size()) {
                    std::string lbl = std::to_string(i + 1) + ")  " + engine_.choices[i]->name;
                    api_.gtk_button_set_label(choice_btns_[i], lbl.c_str());
                    api_.gtk_widget_show(choice_btns_[i]);
                    api_.gtk_widget_set_sensitive(choice_btns_[i], engine_.awaiting_next ? 0 : 1);
                    if (engine_.awaiting_next) {
                        if (static_cast<int>(i) == engine_.correct_choice_idx) {
                            api_.gtk_style_context_add_class(ctx, "choice-correct");
                        } else if (static_cast<int>(i) == engine_.selected_choice_idx) {
                            api_.gtk_style_context_add_class(ctx, "choice-wrong");
                        }
                    }
                } else {
                    api_.gtk_widget_hide(choice_btns_[i]);
                }
            }
        } else {
            // Standard Map Click Quiz
            api_.gtk_label_set_text(prompt_title_lbl_, item ? item->name.c_str() : "");
            if (!engine_.awaiting_next) {
                std::string fb = engine_.hint_active
                    ? "Nápověda aktivní — pojem leží uvnitř oranžového kruhu"
                    : "Klikni na slepou mapu, kde se nachází tento pojem";
                if (!engine_.hint_active && item && item->is_polyline) {
                    fb += " (stačí kliknout kamkoliv na linii)";
                }
                if (engine_.drilling_mistakes) {
                    fb = "[Procvičování chyb] " + fb;
                }
                api_.gtk_label_set_text(feedback_lbl_, fb.c_str());
                api_.gtk_widget_hide(next_btn_);
                api_.gtk_widget_set_sensitive(skip_btn_, 1);
                api_.gtk_widget_set_sensitive(hint_btn_, engine_.hint_active ? 0 : 1);
            } else {
                double km = engine_.last_dist_w * region_width_km(engine_.region);
                int km_i = static_cast<int>(std::round(km));
                std::string fb;
                switch (engine_.last_grade) {
                    case AnswerGrade::Correct:
                        api_.gtk_style_context_add_class(bctx, "grade-ok");
                        fb = "✓ Správně! (odchylka ~" + std::to_string(km_i) + " km) — klikni kamkoliv nebo stiskni Mezerník";
                        break;
                    case AnswerGrade::Close:
                        api_.gtk_style_context_add_class(bctx, "grade-close");
                        fb = "◐ Těsně vedle! (odchylka ~" + std::to_string(km_i) + " km) — přidáno do chyb";
                        break;
                    case AnswerGrade::Wrong:
                        api_.gtk_style_context_add_class(bctx, "grade-wrong");
                        fb = "✗ Vedle! (odchylka ~" + std::to_string(km_i) + " km) — přidáno do chyb";
                        break;
                    case AnswerGrade::Skipped:
                        api_.gtk_style_context_add_class(bctx, "grade-close");
                        fb = "→ Přeskočeno — správná poloha je zvýrazněna na mapě";
                        break;
                    default:
                        break;
                }
                api_.gtk_label_set_text(feedback_lbl_, fb.c_str());
                api_.gtk_widget_show(next_btn_);
                api_.gtk_widget_set_sensitive(skip_btn_, 0);
                api_.gtk_widget_set_sensitive(hint_btn_, 0);
            }
        }
    }

    if (show_choices) api_.gtk_widget_show(choices_bar_);
    else api_.gtk_widget_hide(choices_bar_);

    // Progress bar & stats (including mastered count in current filtered pool)
    double frac = engine_.queue.empty() ? 0.0 :
        static_cast<double>(engine_.total_answered) / static_cast<double>(engine_.queue.size());
    api_.gtk_progress_bar_set_fraction(progress_bar_, std::clamp(frac, 0.0, 1.0));
    std::string ptxt = std::to_string(engine_.total_answered) + " / " + std::to_string(engine_.queue.size());
    api_.gtk_progress_bar_set_text(progress_bar_, ptxt.c_str());

    int mastered_cnt = 0;
    for (const auto* it : engine_.pool) {
        if (mastery_bucket(progress_.get(engine_.region, it->category, it->name)) == MasteryBucket::Mastered) {
            mastered_cnt++;
        }
    }

    std::ostringstream st;
    st << "Správně: " << engine_.correct_count << " / " << engine_.total_answered;
    if (engine_.total_answered > 0) {
        st << " (" << std::fixed << std::setprecision(0) << engine_.accuracy_pct() << " %)";
    }
    st << "\nSérie: " << engine_.streak << "  (rekord: " << engine_.best_streak << ")"
       << "\nZvládnuto v mapě: " << mastered_cnt << " / " << engine_.pool.size();
    api_.gtk_label_set_text(stats_lbl_, st.str().c_str());

    std::string mbtn = "Procvičit chyby (" + std::to_string(engine_.mistakes.size()) + ")";
    api_.gtk_button_set_label(mistakes_btn_, mbtn.c_str());
    api_.gtk_widget_set_sensitive(mistakes_btn_,
        (!engine_.mistakes.empty() && engine_.mode != AppMode::Study) ? 1 : 0);

    if (canvas_) api_.gtk_widget_queue_draw(canvas_);
}

void MistopisApp::draw_pin(gtk3::cairo_t* cr, double x, double y, RGB fill, double radius) {
    api_.cairo_new_path(cr);
    api_.cairo_arc(cr, x, y, radius + 2.5, 0.0, 2.0 * kPi);
    api_.cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.95);
    api_.cairo_fill(cr);

    api_.cairo_new_path(cr);
    api_.cairo_arc(cr, x, y, radius, 0.0, 2.0 * kPi);
    api_.cairo_set_source_rgb(cr, fill.r, fill.g, fill.b);
    api_.cairo_fill(cr);
}

void MistopisApp::draw_label_pill(gtk3::cairo_t* cr, double cx, double cy, const std::string& text,
                                  RGB bg, int canvas_w, int canvas_h, double font_pt) {
    auto* layout = api_.pango_cairo_create_layout(cr);
#ifdef _WIN32
    auto* desc = api_.pango_font_description_from_string("Segoe UI Bold");
#else
    auto* desc = api_.pango_font_description_from_string("Sans Bold");
#endif
    // Use pango_font_description_set_size directly so LC_NUMERIC (e.g. Czech comma)
    // never corrupts decimal font sizes parsed from strings.
    api_.pango_font_description_set_size(
        desc, static_cast<gtk3::gint>(std::round(font_pt * gtk3::PANGO_SCALE)));
    api_.pango_layout_set_font_description(layout, desc);
    api_.pango_layout_set_text(layout, text.c_str(), -1);

    int tw = 0, th = 0;
    api_.pango_layout_get_pixel_size(layout, &tw, &th);

    const double pad_x = 11.0;
    const double pad_y = 5.0;
    const double bw = tw + 2.0 * pad_x;
    const double bh = th + 2.0 * pad_y;
    const double r = std::min(7.0, bh * 0.45);
    double bx = cx - bw * 0.5;
    double by = cy - bh - 16.0;

    if (by < 8.0) by = cy + 16.0;
    bx = std::clamp(bx, 8.0, std::max(8.0, canvas_w - bw - 8.0));
    by = std::clamp(by, 8.0, std::max(8.0, canvas_h - bh - 8.0));

    auto rounded_rect = [&](double x, double y, double w, double h, double rad) {
        api_.cairo_new_path(cr);
        api_.cairo_arc(cr, x + w - rad, y + rad,     rad, -0.5 * kPi, 0.0);
        api_.cairo_arc(cr, x + w - rad, y + h - rad, rad,  0.0,       0.5 * kPi);
        api_.cairo_arc(cr, x + rad,     y + h - rad, rad,  0.5 * kPi, kPi);
        api_.cairo_arc(cr, x + rad,     y + rad,     rad,  kPi,       1.5 * kPi);
        api_.cairo_close_path(cr);
    };

    // Drop shadow
    rounded_rect(bx + 2.0, by + 2.5, bw, bh, r);
    api_.cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.34);
    api_.cairo_fill(cr);

    // Pill fill & crisp border
    rounded_rect(bx, by, bw, bh, r);
    api_.cairo_set_source_rgba(cr, bg.r, bg.g, bg.b, 0.96);
    api_.cairo_fill_preserve(cr);
    api_.cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.95);
    api_.cairo_set_line_width(cr, 2.0);
    api_.cairo_stroke(cr);

    // Subtle dark text shadow for contrast on bright pill colors
    api_.cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.45);
    api_.cairo_move_to(cr, bx + pad_x + 1.0, by + pad_y + 1.0);
    api_.pango_cairo_show_layout(cr, layout);

    api_.cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
    api_.cairo_move_to(cr, bx + pad_x, by + pad_y);
    api_.pango_cairo_show_layout(cr, layout);

    api_.pango_font_description_free(desc);
    api_.g_object_unref(layout);
}

void MistopisApp::draw_item_geometry(gtk3::cairo_t* cr, const GeoItem& item, const DrawRect& mr,
                                     RGB col, double tol_mult, bool show_tol_ring, bool emphasize) {
    double tol_px = item.radius * tol_mult * mr.w;

    if (item.is_polyline && item.points.size() >= 2) {
        api_.cairo_set_line_cap(cr, gtk3::CAIRO_LINE_CAP_ROUND);
        api_.cairo_set_line_join(cr, gtk3::CAIRO_LINE_JOIN_ROUND);

        if (show_tol_ring) {
            api_.cairo_new_path(cr);
            for (size_t i = 0; i < item.points.size(); ++i) {
                double px = mr.x + item.points[i].u * mr.w;
                double py = mr.y + item.points[i].v * mr.h;
                if (i == 0) api_.cairo_move_to(cr, px, py);
                else api_.cairo_line_to(cr, px, py);
            }
            api_.cairo_set_source_rgba(cr, col.r, col.g, col.b, 0.20);
            api_.cairo_set_line_width(cr, std::max(10.0, tol_px * 2.0));
            api_.cairo_stroke(cr);
        }

        api_.cairo_new_path(cr);
        for (size_t i = 0; i < item.points.size(); ++i) {
            double px = mr.x + item.points[i].u * mr.w;
            double py = mr.y + item.points[i].v * mr.h;
            if (i == 0) api_.cairo_move_to(cr, px, py);
            else api_.cairo_line_to(cr, px, py);
        }
        api_.cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.90);
        api_.cairo_set_line_width(cr, emphasize ? 9.0 : 5.5);
        api_.cairo_stroke(cr);

        api_.cairo_new_path(cr);
        for (size_t i = 0; i < item.points.size(); ++i) {
            double px = mr.x + item.points[i].u * mr.w;
            double py = mr.y + item.points[i].v * mr.h;
            if (i == 0) api_.cairo_move_to(cr, px, py);
            else api_.cairo_line_to(cr, px, py);
        }
        api_.cairo_set_source_rgb(cr, col.r, col.g, col.b);
        api_.cairo_set_line_width(cr, emphasize ? 5.0 : 3.0);
        api_.cairo_stroke(cr);
    } else {
        for (const auto& pt : item.points) {
            double px = mr.x + pt.u * mr.w;
            double py = mr.y + pt.v * mr.h;
            if (show_tol_ring) {
                api_.cairo_new_path(cr);
                api_.cairo_arc(cr, px, py, tol_px, 0.0, 2.0 * kPi);
                api_.cairo_set_source_rgba(cr, col.r, col.g, col.b, 0.16);
                api_.cairo_fill_preserve(cr);
                api_.cairo_set_source_rgba(cr, col.r, col.g, col.b, 0.72);
                api_.cairo_set_line_width(cr, 2.0);
                api_.cairo_stroke(cr);
            }
            draw_pin(cr, px, py, col, emphasize ? 7.0 : 4.5);
        }
    }
}

void MistopisApp::draw_canvas(gtk3::cairo_t* cr) {
    int cw = api_.gtk_widget_get_allocated_width(canvas_);
    int ch = api_.gtk_widget_get_allocated_height(canvas_);

    api_.cairo_set_source_rgb(cr, 0.89, 0.91, 0.94);
    api_.cairo_rectangle(cr, 0, 0, cw, ch);
    api_.cairo_fill(cr);

    const auto& m = current_map();
    if (!m.surface) return;

    DrawRect mr = compute_map_rect(cw, ch);

    api_.cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.12);
    api_.cairo_rectangle(cr, mr.x + 3, mr.y + 3, mr.w, mr.h);
    api_.cairo_fill(cr);

    api_.cairo_save(cr);
    api_.cairo_translate(cr, mr.x, mr.y);
    api_.cairo_scale(cr, mr.w / m.width, mr.h / m.height);
    api_.cairo_set_source_surface(cr, m.surface, 0.0, 0.0);
    api_.cairo_pattern_set_filter(api_.cairo_get_source(cr), gtk3::CAIRO_FILTER_BILINEAR);
    api_.cairo_paint(cr);
    api_.cairo_restore(cr);

    api_.cairo_set_source_rgb(cr, 0.58, 0.64, 0.72);
    api_.cairo_set_line_width(cr, 1.5);
    api_.cairo_rectangle(cr, mr.x, mr.y, mr.w, mr.h);
    api_.cairo_stroke(cr);

    double tol_mult = difficulty_multiplier(engine_.difficulty);

    api_.cairo_save(cr);
    api_.cairo_rectangle(cr, 0, 0, cw, ch);
    api_.cairo_clip(cr);

    if (engine_.mode == AppMode::Study) {
        std::string fq = fold_czech(study_query_);
        int match_count = 0;
        const GeoItem* single_match = nullptr;
        auto item_col = [&](const GeoItem& it) {
            if (study_heatmap_) {
                return mastery_color(mastery_bucket(progress_.get(engine_.region, it.category, it.name)));
            }
            return category_color(it.category);
        };

        for (const auto* item : engine_.pool) {
            if (!matches_query(item->name, fq)) continue;
            match_count++;
            single_match = item;
            bool is_hov = (item == hovered_study_item_);
            draw_item_geometry(cr, *item, mr, item_col(*item), tol_mult, is_hov, is_hov);
        }
        if (!fq.empty() && match_count > 0 && match_count <= 8) {
            for (const auto* item : engine_.pool) {
                if (!matches_query(item->name, fq) || item->points.empty()) continue;
                GeoPoint pt = item->anchor_point();
                draw_label_pill(cr, mr.x + pt.u * mr.w, mr.y + pt.v * mr.h,
                                item->name, item_col(*item), cw, ch, 12.5);
            }
        }
        if (hovered_study_item_ && !hovered_study_item_->points.empty()) {
            GeoPoint pt = hovered_study_item_->anchor_point();
            std::string lbl = hovered_study_item_->name + "  •  " + category_name(hovered_study_item_->category);
            draw_label_pill(cr, mr.x + pt.u * mr.w, mr.y + pt.v * mr.h,
                            lbl, item_col(*hovered_study_item_), cw, ch, 14.0);
        } else if (match_count == 1 && single_match && !single_match->points.empty()) {
            GeoPoint pt = single_match->anchor_point();
            RGB c = item_col(*single_match);
            draw_item_geometry(cr, *single_match, mr, c, tol_mult, true, true);
            draw_label_pill(cr, mr.x + pt.u * mr.w, mr.y + pt.v * mr.h,
                            single_match->name, c, cw, ch, 14.0);
        }
    } else if (engine_.mode == AppMode::ReverseQuiz && engine_.current_item()) {
        const GeoItem* item = engine_.current_item();
        RGB col = {0.15, 0.45, 0.90};
        if (engine_.awaiting_next) {
            col = (engine_.last_grade == AnswerGrade::Correct) ? RGB{0.06, 0.65, 0.35} : RGB{0.86, 0.16, 0.16};
        }
        draw_item_geometry(cr, *item, mr, col, tol_mult, true, true);
        if (engine_.awaiting_next) {
            GeoPoint pt = item->anchor_point();
            draw_label_pill(cr, mr.x + pt.u * mr.w, mr.y + pt.v * mr.h, item->name, col, cw, ch, 14.0);
        }
    } else if (engine_.mode == AppMode::Quiz) {
        // Draw active hint region before answering
        if (!engine_.awaiting_next && engine_.hint_active) {
            double hx = mr.x + engine_.hint_center.u * mr.w;
            double hy = mr.y + engine_.hint_center.v * mr.h;
            double hr = engine_.hint_radius_w * mr.w;
            api_.cairo_new_path(cr);
            api_.cairo_arc(cr, hx, hy, hr, 0.0, 2.0 * kPi);
            api_.cairo_set_source_rgba(cr, 0.96, 0.62, 0.04, 0.14);
            api_.cairo_fill_preserve(cr);
            double dashes[2] = {8.0, 6.0};
            api_.cairo_set_dash(cr, dashes, 2, 0.0);
            api_.cairo_set_source_rgba(cr, 0.85, 0.47, 0.02, 0.85);
            api_.cairo_set_line_width(cr, 2.5);
            api_.cairo_stroke(cr);
            api_.cairo_set_dash(cr, nullptr, 0, 0.0);
        }

        if (engine_.awaiting_next && engine_.current_item()) {
            const GeoItem* item = engine_.current_item();
            RGB target_col = {0.06, 0.65, 0.35};
            if (engine_.last_grade == AnswerGrade::Skipped) {
                target_col = {0.15, 0.45, 0.88};
            }

            draw_item_geometry(cr, *item, mr, target_col, tol_mult, true, true);

            if (engine_.has_last_click) {
                double cx = mr.x + engine_.last_click.u * mr.w;
                double cy = mr.y + engine_.last_click.v * mr.h;
                double tx = mr.x + engine_.last_nearest.u * mr.w;
                double ty = mr.y + engine_.last_nearest.v * mr.h;

                RGB click_col = {0.86, 0.16, 0.16};
                if (engine_.last_grade == AnswerGrade::Correct) click_col = {0.05, 0.58, 0.30};
                else if (engine_.last_grade == AnswerGrade::Close) click_col = {0.88, 0.54, 0.05};

                if (engine_.last_grade != AnswerGrade::Correct) {
                    double dashes[2] = {7.0, 5.0};
                    api_.cairo_set_dash(cr, dashes, 2, 0.0);
                    api_.cairo_set_source_rgba(cr, click_col.r, click_col.g, click_col.b, 0.85);
                    api_.cairo_set_line_width(cr, 2.5);
                    api_.cairo_move_to(cr, cx, cy);
                    api_.cairo_line_to(cr, tx, ty);
                    api_.cairo_stroke(cr);
                    api_.cairo_set_dash(cr, nullptr, 0, 0.0);
                }
                draw_pin(cr, cx, cy, click_col, 6.0);
            }

            double lx = mr.x + engine_.last_nearest.u * mr.w;
            double ly = mr.y + engine_.last_nearest.v * mr.h;
            draw_label_pill(cr, lx, ly, item->name, target_col, cw, ch, 14.0);
        }
    }

    api_.cairo_restore(cr);
}

// ==================== CALLBACKS ====================

void MistopisApp::cb_destroy(gtk3::GtkWidget*, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    self->progress_.save(self->progress_path_);
    self->api_.gtk_main_quit();
}

gtk3::gboolean MistopisApp::cb_draw(gtk3::GtkWidget*, gtk3::cairo_t* cr, void* data) {
    static_cast<MistopisApp*>(data)->draw_canvas(cr);
    return 0;
}

gtk3::gboolean MistopisApp::cb_button_press(gtk3::GtkWidget*, gtk3::GdkEvent* ev, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    double x = 0.0, y = 0.0;
    unsigned int btn = 0;
    self->api_.gdk_event_get_coords(ev, &x, &y);
    self->api_.gdk_event_get_button(ev, &btn);
    self->api_.gtk_widget_grab_focus(self->canvas_);

    self->pointer_down_ = true;
    self->pointer_btn_ = btn;
    self->down_x_ = x;
    self->down_y_ = y;
    self->last_drag_x_ = x;
    self->last_drag_y_ = y;
    self->is_dragging_ = false;
    return 1;
}

gtk3::gboolean MistopisApp::cb_button_release(gtk3::GtkWidget*, gtk3::GdkEvent* ev, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    double x = 0.0, y = 0.0;
    unsigned int btn = 0;
    self->api_.gdk_event_get_coords(ev, &x, &y);
    self->api_.gdk_event_get_button(ev, &btn);

    bool was_drag = self->is_dragging_;
    self->pointer_down_ = false;
    self->is_dragging_ = false;

    if (btn == 1 && !was_drag && self->engine_.mode != AppMode::Study) {
        if (self->engine_.awaiting_next) {
            self->engine_.next_question();
            self->refresh_ui();
        } else if (self->engine_.mode == AppMode::Quiz && !self->engine_.finished && self->engine_.current_item()) {
            double u = 0.0, v = 0.0;
            if (self->widget_to_norm(x, y, u, v)) {
                const auto& m = self->current_map();
                double aspect = static_cast<double>(m.height) / static_cast<double>(m.width);
                self->engine_.submit_click(u, v, aspect);
                self->record_last_answer();
                self->refresh_ui();
            }
        }
    }
    return 1;
}

gtk3::gboolean MistopisApp::cb_motion(gtk3::GtkWidget*, gtk3::GdkEvent* ev, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    double x = 0.0, y = 0.0;
    self->api_.gdk_event_get_coords(ev, &x, &y);
    self->hover_x_ = x;
    self->hover_y_ = y;
    self->has_hover_ = true;

    if (self->pointer_down_) {
        double dist_from_down = std::hypot(x - self->down_x_, y - self->down_y_);
        if (self->pointer_btn_ == 2 || self->pointer_btn_ == 3 || dist_from_down > 6.0) {
            self->is_dragging_ = true;
        }
        if (self->is_dragging_) {
            self->pan_x_ += (x - self->last_drag_x_);
            self->pan_y_ += (y - self->last_drag_y_);
            self->clamp_pan();
            self->last_drag_x_ = x;
            self->last_drag_y_ = y;
            self->api_.gtk_widget_queue_draw(self->canvas_);
            return 1;
        }
    }

    if (self->engine_.mode == AppMode::Study) {
        double u = 0.0, v = 0.0;
        const GeoItem* best_item = nullptr;
        if (self->widget_to_norm(x, y, u, v)) {
            const auto& m = self->current_map();
            double aspect = static_cast<double>(m.height) / static_cast<double>(m.width);
            int cw = self->api_.gtk_widget_get_allocated_width(self->canvas_);
            int ch = self->api_.gtk_widget_get_allocated_height(self->canvas_);
            DrawRect mr = self->compute_map_rect(cw, ch);
            double thresh_w = 18.0 / std::max(1.0, mr.w);
            double best_d = thresh_w;
            std::string fq = fold_czech(self->study_query_);
            for (const auto* it : self->engine_.pool) {
                if (!matches_query(it->name, fq)) continue;
                auto res = distance_to_item(*it, u, v, aspect);
                if (res.dist_w < best_d) {
                    best_d = res.dist_w;
                    best_item = it;
                }
            }
        }
        // Fix Bug 4: lightweight hover update without full sidebar relayout
        if (best_item != self->hovered_study_item_) {
            self->hovered_study_item_ = best_item;
            self->update_study_hover_label();
            self->api_.gtk_widget_queue_draw(self->canvas_);
        }
    }
    return 0;
}

gtk3::gboolean MistopisApp::cb_leave(gtk3::GtkWidget*, gtk3::GdkEvent*, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    self->has_hover_ = false;
    if (self->hovered_study_item_) {
        self->hovered_study_item_ = nullptr;
        self->update_study_hover_label();
        self->api_.gtk_widget_queue_draw(self->canvas_);
    }
    return 0;
}

gtk3::gboolean MistopisApp::cb_scroll(gtk3::GtkWidget*, gtk3::GdkEvent* ev, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    double x = 0.0, y = 0.0;
    self->api_.gdk_event_get_coords(ev, &x, &y);

    int dir = -1;
    if (self->api_.gdk_event_get_scroll_direction(ev, &dir)) {
        if (dir == gtk3::GDK_SCROLL_UP) {
            self->zoom_at(1.22, x, y);
            return 1;
        }
        if (dir == gtk3::GDK_SCROLL_DOWN) {
            self->zoom_at(1.0 / 1.22, x, y);
            return 1;
        }
    }
    double dx = 0.0, dy = 0.0;
    if (self->api_.gdk_event_get_scroll_deltas(ev, &dx, &dy)) {
        if (dy < -0.01) self->zoom_at(1.18, x, y);
        else if (dy > 0.01) self->zoom_at(1.0 / 1.18, x, y);
        return 1;
    }
    return 0;
}

gtk3::gboolean MistopisApp::cb_key_press(gtk3::GtkWidget*, gtk3::GdkEvent* ev, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    if (self->study_search_entry_ && self->api_.gtk_widget_has_focus(self->study_search_entry_)) {
        return 0;
    }
    unsigned int kv = 0;
    if (!self->api_.gdk_event_get_keyval(ev, &kv)) return 0;

    if (kv == gtk3::GDK_KEY_space || kv == gtk3::GDK_KEY_Return || kv == gtk3::GDK_KEY_KP_Enter) {
        if (self->engine_.mode != AppMode::Study && self->engine_.awaiting_next) {
            self->engine_.next_question();
            self->refresh_ui();
            return 1;
        }
    } else if (kv == gtk3::GDK_KEY_h || kv == gtk3::GDK_KEY_H) {
        if (self->engine_.mode == AppMode::Quiz && !self->engine_.awaiting_next && !self->engine_.finished) {
            const auto& m = self->current_map();
            double aspect = static_cast<double>(m.height) / static_cast<double>(m.width);
            self->engine_.request_hint(aspect);
            self->refresh_ui();
            return 1;
        }
    } else if (kv == gtk3::GDK_KEY_n || kv == gtk3::GDK_KEY_N) {
        if (self->engine_.mode != AppMode::Study && !self->engine_.awaiting_next && !self->engine_.finished) {
            self->engine_.skip_current();
            self->record_last_answer();
            self->refresh_ui();
            return 1;
        }
    } else if (kv >= gtk3::GDK_KEY_1 && kv <= gtk3::GDK_KEY_4) {
        if (self->engine_.mode == AppMode::ReverseQuiz && !self->engine_.awaiting_next && !self->engine_.finished) {
            int idx = static_cast<int>(kv - gtk3::GDK_KEY_1);
            if (static_cast<size_t>(idx) < self->engine_.choices.size()) {
                self->engine_.submit_choice(idx);
                self->record_last_answer();
                self->refresh_ui();
                return 1;
            }
        }
    } else if (kv == gtk3::GDK_KEY_r || kv == gtk3::GDK_KEY_R) {
        self->reset_view();
        return 1;
    } else if (kv == gtk3::GDK_KEY_plus || kv == gtk3::GDK_KEY_equal) {
        int cw = self->api_.gtk_widget_get_allocated_width(self->canvas_);
        int ch = self->api_.gtk_widget_get_allocated_height(self->canvas_);
        self->zoom_at(1.25, cw * 0.5, ch * 0.5);
        return 1;
    } else if (kv == gtk3::GDK_KEY_minus) {
        int cw = self->api_.gtk_widget_get_allocated_width(self->canvas_);
        int ch = self->api_.gtk_widget_get_allocated_height(self->canvas_);
        self->zoom_at(1.0 / 1.25, cw * 0.5, ch * 0.5);
        return 1;
    }
    return 0;
}

void MistopisApp::cb_region_clicked(gtk3::GtkWidget* w, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    if (self->updating_ui_) return;
    for (int i = 0; i < 3; ++i) {
        if (self->region_btns_[i] == w) {
            Region target = static_cast<Region>(i);
            // Fix Bug 2: clicking already-active region must NOT reset the quiz
            if (target == self->engine_.region) {
                self->updating_ui_ = true;
                self->api_.gtk_toggle_button_set_active(w, 1);
                self->updating_ui_ = false;
                return;
            }
            self->select_region(target);
            return;
        }
    }
}

void MistopisApp::cb_cat_toggled(gtk3::GtkWidget*, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    if (self->updating_ui_) return;
    self->on_filters_changed();
}

void MistopisApp::cb_all_cats(gtk3::GtkWidget*, void* data) {
    static_cast<MistopisApp*>(data)->set_all_filters(true);
}

void MistopisApp::cb_no_cats(gtk3::GtkWidget*, void* data) {
    static_cast<MistopisApp*>(data)->set_all_filters(false);
}

void MistopisApp::cb_mode_quiz(gtk3::GtkWidget* w, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    if (self->updating_ui_) return;
    if (self->engine_.mode == AppMode::Quiz) {
        self->updating_ui_ = true;
        self->api_.gtk_toggle_button_set_active(w, 1);
        self->updating_ui_ = false;
        return;
    }
    self->select_mode(AppMode::Quiz);
}

void MistopisApp::cb_mode_reverse(gtk3::GtkWidget* w, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    if (self->updating_ui_) return;
    if (self->engine_.mode == AppMode::ReverseQuiz) {
        self->updating_ui_ = true;
        self->api_.gtk_toggle_button_set_active(w, 1);
        self->updating_ui_ = false;
        return;
    }
    self->select_mode(AppMode::ReverseQuiz);
}

void MistopisApp::cb_mode_study(gtk3::GtkWidget* w, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    if (self->updating_ui_) return;
    if (self->engine_.mode == AppMode::Study) {
        self->updating_ui_ = true;
        self->api_.gtk_toggle_button_set_active(w, 1);
        self->updating_ui_ = false;
        return;
    }
    self->select_mode(AppMode::Study);
}

void MistopisApp::cb_search_changed(gtk3::GtkWidget*, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    const char* txt = self->api_.gtk_entry_get_text(self->study_search_entry_);
    self->study_query_ = txt ? txt : "";

    // Auto-center if search narrows down to a single item
    std::string fq = fold_czech(self->study_query_);
    if (!fq.empty()) {
        int matches = 0;
        const GeoItem* single = nullptr;
        for (const auto* it : self->engine_.pool) {
            if (matches_query(it->name, fq)) {
                matches++;
                single = it;
            }
        }
        if (matches == 1 && single) {
            self->center_on_item(*single, 2.2);
        }
    }
    self->refresh_ui();
}

void MistopisApp::cb_heatmap_toggled(gtk3::GtkWidget*, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    self->study_heatmap_ = self->api_.gtk_toggle_button_get_active(self->study_heatmap_chk_) != 0;
    self->api_.gtk_widget_queue_draw(self->canvas_);
}

void MistopisApp::cb_diff_changed(gtk3::GtkWidget*, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    int idx = self->api_.gtk_combo_box_get_active(self->diff_combo_);
    if (idx >= 0 && idx <= 2) {
        self->engine_.difficulty = static_cast<Difficulty>(idx);
        self->refresh_ui();
    }
}

void MistopisApp::cb_round_changed(gtk3::GtkWidget*, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    int idx = self->api_.gtk_combo_box_get_active(self->round_combo_);
    static constexpr int limits[4] = {0, 10, 20, 50};
    if (idx >= 0 && idx < 4) {
        self->engine_.round_limit = limits[idx];
        self->restart_quiz(false);
    }
}

void MistopisApp::cb_repeat_toggled(gtk3::GtkWidget*, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    self->engine_.repeat_mistakes_in_round = self->api_.gtk_toggle_button_get_active(self->repeat_chk_) != 0;
}

void MistopisApp::cb_smart_toggled(gtk3::GtkWidget*, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    self->engine_.smart_order = self->api_.gtk_toggle_button_get_active(self->smart_chk_) != 0;
    self->restart_quiz(false);
}

void MistopisApp::cb_restart(gtk3::GtkWidget*, void* data) {
    static_cast<MistopisApp*>(data)->restart_quiz(false);
}

void MistopisApp::cb_drill_mistakes(gtk3::GtkWidget*, void* data) {
    static_cast<MistopisApp*>(data)->restart_quiz(true);
}

void MistopisApp::cb_hint(gtk3::GtkWidget*, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    const auto& m = self->current_map();
    double aspect = static_cast<double>(m.height) / static_cast<double>(m.width);
    self->engine_.request_hint(aspect);
    self->refresh_ui();
}

void MistopisApp::cb_skip(gtk3::GtkWidget*, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    self->engine_.skip_current();
    self->record_last_answer();
    self->refresh_ui();
}

void MistopisApp::cb_next(gtk3::GtkWidget*, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    self->engine_.next_question();
    self->refresh_ui();
}

void MistopisApp::cb_choice_clicked(gtk3::GtkWidget* w, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    for (size_t i = 0; i < 4; ++i) {
        if (self->choice_btns_[i] == w) {
            self->engine_.submit_choice(static_cast<int>(i));
            self->record_last_answer();
            self->refresh_ui();
            return;
        }
    }
}

void MistopisApp::cb_zoom_in(gtk3::GtkWidget*, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    int cw = self->api_.gtk_widget_get_allocated_width(self->canvas_);
    int ch = self->api_.gtk_widget_get_allocated_height(self->canvas_);
    self->zoom_at(1.3, cw * 0.5, ch * 0.5);
}

void MistopisApp::cb_zoom_out(gtk3::GtkWidget*, void* data) {
    auto* self = static_cast<MistopisApp*>(data);
    int cw = self->api_.gtk_widget_get_allocated_width(self->canvas_);
    int ch = self->api_.gtk_widget_get_allocated_height(self->canvas_);
    self->zoom_at(1.0 / 1.3, cw * 0.5, ch * 0.5);
}

void MistopisApp::cb_zoom_reset(gtk3::GtkWidget*, void* data) {
    static_cast<MistopisApp*>(data)->reset_view();
}

} // namespace mistopis
