#include "../src/data.hpp"
#include "../src/model.hpp"
#include "../src/progress.hpp"

#include <cmath>
#include <filesystem>
#include <iostream>
#include <set>
#include <string>

using namespace mistopis;

namespace {

int g_failed = 0;

void check(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "[FAIL] line " << line << ": " << expr << "\n";
        g_failed++;
    }
}

#define CHECK(x) check((x), #x, __LINE__)

void test_datasets() {
    CHECK(get_cr_items().size() == 274);
    CHECK(get_evropa_items().size() == 346);
    CHECK(get_svet_items().size() == 569);

    for (Region r : {Region::CR, Region::Evropa, Region::Svet}) {
        std::set<std::pair<std::string, int>> seen;
        for (const auto& it : get_items(r)) {
            CHECK(!it.name.empty());
            CHECK(!it.points.empty());
            CHECK(it.radius > 0.0f && it.radius < 0.25f);
            if (it.is_polyline) {
                CHECK(it.points.size() >= 2);
            }
            for (const auto& p : it.points) {
                CHECK(p.u > 0.0f && p.u < 1.0f);
                CHECK(p.v > 0.0f && p.v < 1.0f);
            }
            auto key = std::make_pair(it.name, static_cast<int>(it.category));
            CHECK(seen.insert(key).second);
        }
    }
}

void test_geometry() {
    GeoItem city{"Praha", Category::Mesta, {{0.40f, 0.50f}}, 0.02f, false};
    auto r1 = distance_to_item(city, 0.40, 0.50, 0.5);
    CHECK(r1.dist_w < 1e-6);

    auto r2 = distance_to_item(city, 0.43, 0.58, 0.5);
    // du = 0.03, dv * aspect = 0.08 * 0.5 = 0.04 => hypot = 0.05
    CHECK(std::abs(r2.dist_w - 0.05) < 1e-5);

    GeoItem river{"Labe", Category::Reky, {{0.20f, 0.50f}, {0.60f, 0.50f}}, 0.02f, true};
    auto r3 = distance_to_item(river, 0.40, 0.50, 0.5);
    CHECK(r3.dist_w < 1e-6);
    CHECK(std::abs(r3.nearest_pt.u - 0.40f) < 1e-5f);

    GeoItem multi{"Smrk", Category::Orografie, {{0.20f, 0.20f}, {0.80f, 0.80f}}, 0.02f, false};
    auto r4 = distance_to_item(multi, 0.50, 0.50, 1.0);
    // Not a polyline: distance to midpoint must be ~0.424, not 0!
    CHECK(r4.dist_w > 0.40);
}

void test_quiz_engine_and_bugfixes() {
    QuizEngine eng;
    eng.region = Region::CR;
    eng.filters = {false, true, false, true, false, false}; // Města + Řeky
    eng.round_limit = 10;
    eng.repeat_mistakes_in_round = true;
    eng.smart_order = false;

    eng.rebuild_pool(get_cr_items(), false);
    CHECK(eng.pool.size() == 123 + 40);
    CHECK(eng.queue.size() == 10);
    CHECK(eng.current_item() != nullptr);

    // Hint must contain target anchor inside hint circle
    const GeoItem* first = eng.current_item();
    double aspect = 1872.0 / 3490.0;
    eng.request_hint(aspect);
    CHECK(eng.hint_active);
    GeoPoint anchor = first->anchor_point();
    double d_hint = std::hypot(anchor.u - eng.hint_center.u, (anchor.v - eng.hint_center.v) * aspect);
    CHECK(d_hint <= eng.hint_radius_w + 1e-4);

    // Skip must use midpoint anchor and trigger Leitner re-insertion
    size_t q_before = eng.queue.size();
    eng.skip_current();
    CHECK(eng.last_grade == AnswerGrade::Skipped);
    CHECK(std::abs(eng.last_nearest.u - anchor.u) < 1e-5f);
    CHECK(eng.mistakes.size() == 1);
    CHECK(eng.queue.size() == q_before + 1); // re-inserted in round!

    // Bug 3 regression: mistake drill must NOT shrink eng.pool!
    size_t full_pool = eng.pool.size();
    eng.rebuild_pool(get_cr_items(), true);
    CHECK(eng.drilling_mistakes);
    CHECK(eng.queue.size() == 1);
    CHECK(eng.pool.size() == full_pool);

    // Reverse quiz choices
    eng.mode = AppMode::ReverseQuiz;
    eng.prepare_choices();
    CHECK(eng.choices.size() == 4);
    CHECK(eng.correct_choice_idx >= 0 && eng.correct_choice_idx < 4);
    CHECK(eng.choices[static_cast<size_t>(eng.correct_choice_idx)] == eng.current_item());

    eng.submit_choice(eng.correct_choice_idx);
    CHECK(eng.last_grade == AnswerGrade::Correct);
    CHECK(eng.correct_count == 1);
}

void test_progress_store() {
    ProgressStore store;
    store.record(Region::CR, Category::Mesta, "Praha", true, false);
    store.record(Region::CR, Category::Mesta, "Praha", true, false);
    store.record(Region::CR, Category::Mesta, "Praha", true, false);
    store.record(Region::CR, Category::Mesta, "Aš", false, false);
    store.record(Region::CR, Category::Mesta, "Aš", false, false);

    CHECK(mastery_bucket(store.get(Region::CR, Category::Mesta, "Praha")) == MasteryBucket::Mastered);
    CHECK(mastery_bucket(store.get(Region::CR, Category::Mesta, "Aš")) == MasteryBucket::Weak);
    CHECK(mastery_bucket(store.get(Region::CR, Category::Mesta, "Brno")) == MasteryBucket::Unseen);

    double p_weak = store.priority_score(Region::CR, Category::Mesta, "Aš");
    double p_unseen = store.priority_score(Region::CR, Category::Mesta, "Brno");
    double p_mastered = store.priority_score(Region::CR, Category::Mesta, "Praha");
    CHECK(p_weak > p_unseen);
    CHECK(p_unseen > p_mastered);

    auto tmp = std::filesystem::temp_directory_path() / "mistopis_test_progress.tsv";
    CHECK(store.save(tmp));

    ProgressStore loaded;
    CHECK(loaded.load(tmp));
    CHECK(loaded.size() == 2);
    const auto* praha = loaded.get(Region::CR, Category::Mesta, "Praha");
    CHECK(praha != nullptr && praha->correct == 3 && praha->mastery == 3);
    std::filesystem::remove(tmp);
}

} // namespace

int main() {
    test_datasets();
    test_geometry();
    test_quiz_engine_and_bugfixes();
    test_progress_store();

    if (g_failed == 0) {
        std::cout << "ALL TESTS PASSED!\n";
        return 0;
    }
    std::cerr << g_failed << " test assertion(s) failed.\n";
    return 1;
}
