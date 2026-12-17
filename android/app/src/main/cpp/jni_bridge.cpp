#include <jni.h>

#include "src/data.hpp"
#include "src/model.hpp"
#include "src/progress.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <mutex>
#include <sstream>
#include <string>

namespace {

using namespace mistopis;

struct AndroidEngineState {
    std::mutex mtx;
    QuizEngine engine;
    ProgressStore progress;
    std::filesystem::path progress_path;
    bool initialized = false;
};

AndroidEngineState& state() {
    static AndroidEngineState s;
    return s;
}

std::string json_escape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 8);
    for (unsigned char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
        }
    }
    return out;
}

void write_item_json(std::ostringstream& oss, const GeoItem& it, const ProgressStore& prog, Region r) {
    const ItemProgress* p = prog.get(r, it.category, it.name);
    int bucket = static_cast<int>(mastery_bucket(p));
    int p_corr = p ? p->correct : 0;
    int p_tot = p ? p->total() : 0;

    oss << "{\"name\":\"" << json_escape(it.name) << "\""
        << ",\"cat\":" << static_cast<int>(it.category)
        << ",\"catName\":\"" << json_escape(category_name(it.category)) << "\""
        << ",\"radius\":" << it.radius
        << ",\"poly\":" << (it.is_polyline ? "true" : "false")
        << ",\"bucket\":" << bucket
        << ",\"pCorrect\":" << p_corr
        << ",\"pTotal\":" << p_tot
        << ",\"pts\":[";
    for (size_t i = 0; i < it.points.size(); ++i) {
        if (i > 0) oss << ',';
        oss << '[' << it.points[i].u << ',' << it.points[i].v << ']';
    }
    oss << "]}";
}

void rebuild_locked(AndroidEngineState& st, bool only_mistakes) {
    Region reg = st.engine.region;
    auto prio = [&st, reg](const GeoItem& item) {
        return st.progress.priority_score(reg, item.category, item.name);
    };
    st.engine.rebuild_pool(get_items(reg), only_mistakes, prio);
}

void record_last_locked(AndroidEngineState& st) {
    const GeoItem* item = st.engine.current_item();
    if (!item) return;
    bool ok = (st.engine.last_grade == AnswerGrade::Correct);
    st.progress.record(st.engine.region, item->category, item->name, ok, st.engine.hint_active);
    if (!st.progress_path.empty()) {
        st.progress.save(st.progress_path);
    }
}

std::string build_state_json_locked(const AndroidEngineState& st) {
    const auto& eng = st.engine;
    std::ostringstream oss;
    oss << "{";
    oss << "\"region\":" << static_cast<int>(eng.region);
    oss << ",\"regionName\":\"" << json_escape(region_name(eng.region)) << "\"";
    oss << ",\"mapFile\":\"" << json_escape(region_map_filename(eng.region)) << "\"";
    oss << ",\"widthKm\":" << region_width_km(eng.region);
    oss << ",\"mode\":" << static_cast<int>(eng.mode);
    oss << ",\"difficulty\":" << static_cast<int>(eng.difficulty);
    oss << ",\"tolMult\":" << difficulty_multiplier(eng.difficulty);
    oss << ",\"roundLimit\":" << eng.round_limit;
    oss << ",\"repeatMistakes\":" << (eng.repeat_mistakes_in_round ? "true" : "false");
    oss << ",\"smartOrder\":" << (eng.smart_order ? "true" : "false");

    // Category counts & filter booleans
    std::array<int, static_cast<size_t>(Category::Count)> counts{};
    for (const auto& it : get_items(eng.region)) {
        counts[static_cast<size_t>(it.category)]++;
    }
    oss << ",\"catCounts\":[";
    for (size_t i = 0; i < counts.size(); ++i) {
        if (i > 0) oss << ',';
        oss << counts[i];
    }
    oss << "],\"filters\":[";
    for (size_t i = 0; i < eng.filters.size(); ++i) {
        if (i > 0) oss << ',';
        oss << (eng.filters[i] ? "true" : "false");
    }
    oss << "]";

    // Stats
    int mastered = 0;
    for (const auto* it : eng.pool) {
        if (mastery_bucket(st.progress.get(eng.region, it->category, it->name)) == MasteryBucket::Mastered) {
            mastered++;
        }
    }
    oss << ",\"poolSize\":" << eng.pool.size();
    oss << ",\"queueSize\":" << eng.queue.size();
    oss << ",\"answered\":" << eng.total_answered;
    oss << ",\"correct\":" << eng.correct_count;
    oss << ",\"streak\":" << eng.streak;
    oss << ",\"bestStreak\":" << eng.best_streak;
    oss << ",\"mistakesCount\":" << eng.mistakes.size();
    oss << ",\"masteredCount\":" << mastered;
    oss << ",\"accuracy\":" << eng.accuracy_pct();
    oss << ",\"awaitingNext\":" << (eng.awaiting_next ? "true" : "false");
    oss << ",\"finished\":" << (eng.finished ? "true" : "false");
    oss << ",\"drillingMistakes\":" << (eng.drilling_mistakes ? "true" : "false");
    oss << ",\"lastGrade\":" << static_cast<int>(eng.last_grade);
    oss << ",\"hasLastClick\":" << (eng.has_last_click ? "true" : "false");
    oss << ",\"lastClick\":[" << eng.last_click.u << "," << eng.last_click.v << "]";
    oss << ",\"lastNearest\":[" << eng.last_nearest.u << "," << eng.last_nearest.v << "]";
    oss << ",\"lastDistKm\":" << static_cast<int>(std::round(eng.last_dist_w * region_width_km(eng.region)));
    oss << ",\"hintActive\":" << (eng.hint_active ? "true" : "false");
    oss << ",\"hintCenter\":[" << eng.hint_center.u << "," << eng.hint_center.v << "]";
    oss << ",\"hintRadius\":" << eng.hint_radius_w;

    // Current item
    const GeoItem* cur = eng.current_item();
    if (cur) {
        oss << ",\"current\":";
        write_item_json(oss, *cur, st.progress, eng.region);
    } else {
        oss << ",\"current\":null";
    }

    // Reverse quiz choices
    oss << ",\"correctChoiceIdx\":" << eng.correct_choice_idx;
    oss << ",\"selectedChoiceIdx\":" << eng.selected_choice_idx;
    oss << ",\"choices\":[";
    for (size_t i = 0; i < eng.choices.size(); ++i) {
        if (i > 0) oss << ',';
        oss << "\"" << json_escape(eng.choices[i]->name) << "\"";
    }
    oss << "]";

    oss << "}";
    return oss.str();
}

std::string build_study_items_json_locked(const AndroidEngineState& st) {
    std::ostringstream oss;
    oss << "[";
    for (size_t i = 0; i < st.engine.pool.size(); ++i) {
        if (i > 0) oss << ',';
        write_item_json(oss, *st.engine.pool[i], st.progress, st.engine.region);
    }
    oss << "]";
    return oss.str();
}

jstring to_jstring(JNIEnv* env, const std::string& s) {
    return env->NewStringUTF(s.c_str());
}

} // namespace

extern "C" {

JNIEXPORT jstring JNICALL
Java_cz_mistopis_app_NativeBridge_init(JNIEnv* env, jclass, jstring jProgressPath) {
    auto& st = state();
    std::lock_guard<std::mutex> lock(st.mtx);
    if (jProgressPath) {
        const char* p = env->GetStringUTFChars(jProgressPath, nullptr);
        if (p) {
            st.progress_path = p;
            env->ReleaseStringUTFChars(jProgressPath, p);
        }
    }
    if (!st.initialized) {
        if (!st.progress_path.empty()) {
            st.progress.load(st.progress_path);
        }
        st.engine.region = Region::CR;
        rebuild_locked(st, false);
        st.initialized = true;
    }
    return to_jstring(env, build_state_json_locked(st));
}

JNIEXPORT jstring JNICALL
Java_cz_mistopis_app_NativeBridge_getStateJson(JNIEnv* env, jclass) {
    auto& st = state();
    std::lock_guard<std::mutex> lock(st.mtx);
    return to_jstring(env, build_state_json_locked(st));
}

JNIEXPORT jstring JNICALL
Java_cz_mistopis_app_NativeBridge_getStudyItemsJson(JNIEnv* env, jclass) {
    auto& st = state();
    std::lock_guard<std::mutex> lock(st.mtx);
    return to_jstring(env, build_study_items_json_locked(st));
}

JNIEXPORT jstring JNICALL
Java_cz_mistopis_app_NativeBridge_selectRegion(JNIEnv* env, jclass, jint regionIdx) {
    auto& st = state();
    std::lock_guard<std::mutex> lock(st.mtx);
    int r = std::clamp(static_cast<int>(regionIdx), 0, 2);
    st.engine.region = static_cast<Region>(r);
    rebuild_locked(st, false);
    return to_jstring(env, build_state_json_locked(st));
}

JNIEXPORT jstring JNICALL
Java_cz_mistopis_app_NativeBridge_selectMode(JNIEnv* env, jclass, jint modeIdx) {
    auto& st = state();
    std::lock_guard<std::mutex> lock(st.mtx);
    int m = std::clamp(static_cast<int>(modeIdx), 0, 2);
    st.engine.mode = static_cast<AppMode>(m);
    if (st.engine.mode == AppMode::ReverseQuiz && !st.engine.awaiting_next && !st.engine.finished) {
        st.engine.prepare_choices();
    }
    return to_jstring(env, build_state_json_locked(st));
}

JNIEXPORT jstring JNICALL
Java_cz_mistopis_app_NativeBridge_setFilters(JNIEnv* env, jclass, jbooleanArray jFilters) {
    auto& st = state();
    std::lock_guard<std::mutex> lock(st.mtx);
    if (jFilters) {
        jsize len = env->GetArrayLength(jFilters);
        jboolean* elems = env->GetBooleanArrayElements(jFilters, nullptr);
        if (elems) {
            for (size_t i = 0; i < st.engine.filters.size() && static_cast<jsize>(i) < len; ++i) {
                st.engine.filters[i] = (elems[i] != JNI_FALSE);
            }
            env->ReleaseBooleanArrayElements(jFilters, elems, JNI_ABORT);
        }
    }
    rebuild_locked(st, false);
    return to_jstring(env, build_state_json_locked(st));
}

JNIEXPORT jstring JNICALL
Java_cz_mistopis_app_NativeBridge_setSettings(JNIEnv* env, jclass,
                                              jint difficultyIdx, jint roundLimit,
                                              jboolean repeatMistakes, jboolean smartOrder) {
    auto& st = state();
    std::lock_guard<std::mutex> lock(st.mtx);
    int d = std::clamp(static_cast<int>(difficultyIdx), 0, 2);
    bool need_rebuild = (st.engine.round_limit != static_cast<int>(roundLimit)) ||
                        (st.engine.smart_order != (smartOrder != JNI_FALSE));
    st.engine.difficulty = static_cast<Difficulty>(d);
    st.engine.round_limit = std::max(0, static_cast<int>(roundLimit));
    st.engine.repeat_mistakes_in_round = (repeatMistakes != JNI_FALSE);
    st.engine.smart_order = (smartOrder != JNI_FALSE);
    if (need_rebuild) {
        rebuild_locked(st, false);
    }
    return to_jstring(env, build_state_json_locked(st));
}

JNIEXPORT jstring JNICALL
Java_cz_mistopis_app_NativeBridge_submitClick(JNIEnv* env, jclass, jdouble u, jdouble v, jdouble aspect) {
    auto& st = state();
    std::lock_guard<std::mutex> lock(st.mtx);
    st.engine.submit_click(u, v, aspect);
    record_last_locked(st);
    return to_jstring(env, build_state_json_locked(st));
}

JNIEXPORT jstring JNICALL
Java_cz_mistopis_app_NativeBridge_submitChoice(JNIEnv* env, jclass, jint idx) {
    auto& st = state();
    std::lock_guard<std::mutex> lock(st.mtx);
    st.engine.submit_choice(static_cast<int>(idx));
    record_last_locked(st);
    return to_jstring(env, build_state_json_locked(st));
}

JNIEXPORT jstring JNICALL
Java_cz_mistopis_app_NativeBridge_requestHint(JNIEnv* env, jclass, jdouble aspect) {
    auto& st = state();
    std::lock_guard<std::mutex> lock(st.mtx);
    st.engine.request_hint(aspect);
    return to_jstring(env, build_state_json_locked(st));
}

JNIEXPORT jstring JNICALL
Java_cz_mistopis_app_NativeBridge_skipCurrent(JNIEnv* env, jclass) {
    auto& st = state();
    std::lock_guard<std::mutex> lock(st.mtx);
    st.engine.skip_current();
    record_last_locked(st);
    return to_jstring(env, build_state_json_locked(st));
}

JNIEXPORT jstring JNICALL
Java_cz_mistopis_app_NativeBridge_nextQuestion(JNIEnv* env, jclass) {
    auto& st = state();
    std::lock_guard<std::mutex> lock(st.mtx);
    st.engine.next_question();
    return to_jstring(env, build_state_json_locked(st));
}

JNIEXPORT jstring JNICALL
Java_cz_mistopis_app_NativeBridge_restartQuiz(JNIEnv* env, jclass, jboolean onlyMistakes) {
    auto& st = state();
    std::lock_guard<std::mutex> lock(st.mtx);
    rebuild_locked(st, onlyMistakes != JNI_FALSE);
    return to_jstring(env, build_state_json_locked(st));
}

} // extern "C"
