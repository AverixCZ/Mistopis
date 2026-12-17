#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace mistopis {

enum class Region : int {
    CR = 0,
    Evropa = 1,
    Svet = 2
};

enum class Category : int {
    StatyARegiony = 0,
    Mesta = 1,
    Orografie = 2,
    Reky = 3,
    OstatniHydrosfera = 4,
    OstatniPojmy = 5,
    Count = 6
};

enum class Difficulty : int {
    Prisna = 0,   // 0.72x radius
    Normalni = 1, // 1.00x radius
    Volna = 2     // 1.45x radius
};

enum class AppMode : int {
    Quiz = 0,
    Study = 1
};

inline const char* region_name(Region r) {
    switch (r) {
        case Region::CR:     return "Česká republika";
        case Region::Evropa: return "Evropa";
        case Region::Svet:   return "Svět";
    }
    return "";
}

inline const char* region_map_filename(Region r) {
    switch (r) {
        case Region::CR:     return "cr.jpg";
        case Region::Evropa: return "evropa.jpg";
        case Region::Svet:   return "svet.jpg";
    }
    return "";
}

// Approximate full-width scale in kilometers (for intuitive distance readout)
inline double region_width_km(Region r) {
    switch (r) {
        case Region::CR:     return 555.0;   // ~7.5 deg lon at 50N
        case Region::Evropa: return 4200.0;
        case Region::Svet:   return 38000.0;
    }
    return 1000.0;
}

inline const char* category_name(Category c) {
    switch (c) {
        case Category::StatyARegiony:     return "Státy a regiony";
        case Category::Mesta:             return "Města";
        case Category::Orografie:         return "Orografie";
        case Category::Reky:              return "Řeky";
        case Category::OstatniHydrosfera: return "Ostatní hydrosféra";
        case Category::OstatniPojmy:      return "Ostatní pojmy";
        default:                          return "";
    }
}

struct RGB {
    double r, g, b;
};

inline RGB category_color(Category c) {
    switch (c) {
        case Category::StatyARegiony:     return {0.56, 0.22, 0.72}; // purple
        case Category::Mesta:             return {0.86, 0.19, 0.19}; // crimson
        case Category::Orografie:         return {0.67, 0.36, 0.12}; // brown/ochre
        case Category::Reky:              return {0.10, 0.44, 0.85}; // royal blue
        case Category::OstatniHydrosfera: return {0.04, 0.62, 0.70}; // teal/cyan
        case Category::OstatniPojmy:      return {0.14, 0.58, 0.27}; // forest green
        default:                          return {0.30, 0.30, 0.30};
    }
}

inline const char* category_hex(Category c) {
    switch (c) {
        case Category::StatyARegiony:     return "#8f38b8";
        case Category::Mesta:             return "#dc3030";
        case Category::Orografie:         return "#ab5c1f";
        case Category::Reky:              return "#1a70d9";
        case Category::OstatniHydrosfera: return "#0a9eb3";
        case Category::OstatniPojmy:      return "#249445";
        default:                          return "#555555";
    }
}

inline double difficulty_multiplier(Difficulty d) {
    switch (d) {
        case Difficulty::Prisna:   return 0.72;
        case Difficulty::Normalni: return 1.00;
        case Difficulty::Volna:    return 1.45;
    }
    return 1.0;
}

struct GeoPoint {
    float u; // normalized X in [0, 1]
    float v; // normalized Y in [0, 1]
};

struct GeoItem {
    std::string name;
    Category category;
    std::vector<GeoPoint> points;
    float radius;     // normalized to image width
    bool is_polyline; // true for continuous rivers / mountain ranges
};

enum class AnswerGrade {
    None,
    Correct,
    Close,
    Wrong,
    Skipped
};

struct NearestResult {
    double dist_w; // distance in units of image width (aspect-corrected!)
    GeoPoint nearest_pt;
};

// Computes Euclidean distance in aspect-corrected normalized width units (1.0 == map width)
inline NearestResult distance_to_item(const GeoItem& item, double click_u, double click_v, double aspect_h_over_w) {
    NearestResult best{1e9, {0.5f, 0.5f}};
    if (item.points.empty()) return best;

    auto dist_pt = [&](double u1, double v1, double u2, double v2) {
        double du = u1 - u2;
        double dv = (v1 - v2) * aspect_h_over_w;
        return std::hypot(du, dv);
    };

    if (item.is_polyline && item.points.size() >= 2) {
        for (size_t i = 0; i + 1 < item.points.size(); ++i) {
            double ax = item.points[i].u;
            double ay = item.points[i].v * aspect_h_over_w;
            double bx = item.points[i + 1].u;
            double by = item.points[i + 1].v * aspect_h_over_w;
            double px = click_u;
            double py = click_v * aspect_h_over_w;

            double abx = bx - ax;
            double aby = by - ay;
            double ab2 = abx * abx + aby * aby;
            double t = 0.0;
            if (ab2 > 1e-12) {
                t = ((px - ax) * abx + (py - ay) * aby) / ab2;
                t = std::clamp(t, 0.0, 1.0);
            }
            double cx = ax + t * abx;
            double cy = ay + t * aby;
            double d = std::hypot(px - cx, py - cy);
            if (d < best.dist_w) {
                best.dist_w = d;
                best.nearest_pt = {static_cast<float>(cx), static_cast<float>(cy / aspect_h_over_w)};
            }
        }
    } else {
        for (const auto& pt : item.points) {
            double d = dist_pt(click_u, click_v, pt.u, pt.v);
            if (d < best.dist_w) {
                best.dist_w = d;
                best.nearest_pt = pt;
            }
        }
    }
    return best;
}

class QuizEngine {
public:
    Region region = Region::CR;
    Difficulty difficulty = Difficulty::Normalni;
    AppMode mode = AppMode::Quiz;
    std::array<bool, static_cast<size_t>(Category::Count)> filters = {true, true, true, true, true, true};

    std::vector<const GeoItem*> pool;
    std::vector<const GeoItem*> queue;
    std::vector<const GeoItem*> mistakes;
    size_t current_idx = 0;

    int total_answered = 0;
    int correct_count = 0;
    int close_count = 0;
    int streak = 0;
    int best_streak = 0;

    bool awaiting_next = false;
    bool finished = false;
    bool drilling_mistakes = false;

    AnswerGrade last_grade = AnswerGrade::None;
    GeoPoint last_click{0.0f, 0.0f};
    GeoPoint last_nearest{0.0f, 0.0f};
    bool has_last_click = false;
    double last_dist_w = 0.0;

    std::mt19937 rng{std::random_device{}()};

    void rebuild_pool(const std::vector<GeoItem>& all_items, bool only_mistakes = false) {
        pool.clear();
        if (only_mistakes && !mistakes.empty()) {
            pool = mistakes;
            drilling_mistakes = true;
        } else {
            drilling_mistakes = false;
            for (const auto& item : all_items) {
                if (filters[static_cast<size_t>(item.category)]) {
                    pool.push_back(&item);
                }
            }
        }
        queue = pool;
        std::shuffle(queue.begin(), queue.end(), rng);
        current_idx = 0;
        total_answered = 0;
        correct_count = 0;
        close_count = 0;
        streak = 0;
        if (only_mistakes) {
            mistakes.clear();
        } else {
            mistakes.clear();
        }
        awaiting_next = false;
        finished = queue.empty();
        last_grade = AnswerGrade::None;
        has_last_click = false;
    }

    const GeoItem* current_item() const {
        if (finished || current_idx >= queue.size()) return nullptr;
        return queue[current_idx];
    }

    void submit_click(double u, double v, double aspect_h_over_w) {
        const GeoItem* item = current_item();
        if (!item || awaiting_next) return;

        auto res = distance_to_item(*item, u, v, aspect_h_over_w);
        double tol = item->radius * difficulty_multiplier(difficulty);
        double close_tol = tol * 1.65;

        last_click = {static_cast<float>(u), static_cast<float>(v)};
        last_nearest = res.nearest_pt;
        has_last_click = true;
        last_dist_w = res.dist_w;
        total_answered++;

        if (res.dist_w <= tol) {
            last_grade = AnswerGrade::Correct;
            correct_count++;
            streak++;
            if (streak > best_streak) best_streak = streak;
        } else if (res.dist_w <= close_tol) {
            last_grade = AnswerGrade::Close;
            close_count++;
            streak = 0;
            add_mistake_unique(item);
        } else {
            last_grade = AnswerGrade::Wrong;
            streak = 0;
            add_mistake_unique(item);
        }
        awaiting_next = true;
    }

    void skip_current() {
        const GeoItem* item = current_item();
        if (!item || awaiting_next) return;
        has_last_click = false;
        last_nearest = item->points.empty() ? GeoPoint{0.5f, 0.5f} : item->points[0];
        last_dist_w = 0.0;
        total_answered++;
        streak = 0;
        last_grade = AnswerGrade::Skipped;
        add_mistake_unique(item);
        awaiting_next = true;
    }

    void next_question() {
        if (!awaiting_next) return;
        awaiting_next = false;
        has_last_click = false;
        last_grade = AnswerGrade::None;
        if (current_idx + 1 < queue.size()) {
            current_idx++;
        } else {
            finished = true;
        }
    }

    double accuracy_pct() const {
        if (total_answered == 0) return 0.0;
        return 100.0 * static_cast<double>(correct_count) / static_cast<double>(total_answered);
    }

private:
    void add_mistake_unique(const GeoItem* item) {
        if (std::find(mistakes.begin(), mistakes.end(), item) == mistakes.end()) {
            mistakes.push_back(item);
        }
    }
};

} // namespace mistopis
