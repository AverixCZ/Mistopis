#pragma once

#include "model.hpp"

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>

namespace mistopis {

struct ItemProgress {
    int correct = 0;
    int wrong = 0;
    int mastery = 0; // 0 (unseen/weak) .. 5 (mastered)
    std::int64_t last_seen = 0;

    int total() const { return correct + wrong; }
    double rate() const {
        int t = total();
        return t == 0 ? 0.0 : static_cast<double>(correct) / static_cast<double>(t);
    }
};

enum class MasteryBucket {
    Unseen,
    Weak,     // red
    Learning, // amber
    Mastered  // green
};

inline MasteryBucket mastery_bucket(const ItemProgress* p) {
    if (!p || p->total() == 0) return MasteryBucket::Unseen;
    if (p->mastery >= 3 || (p->correct >= 2 && p->rate() >= 0.75)) return MasteryBucket::Mastered;
    if (p->mastery <= 1 && p->wrong > p->correct) return MasteryBucket::Weak;
    return MasteryBucket::Learning;
}

inline RGB mastery_color(MasteryBucket b) {
    switch (b) {
        case MasteryBucket::Mastered: return {0.09, 0.64, 0.29}; // green
        case MasteryBucket::Learning: return {0.88, 0.56, 0.06}; // amber
        case MasteryBucket::Weak:     return {0.85, 0.18, 0.18}; // red
        case MasteryBucket::Unseen:   return {0.42, 0.48, 0.56}; // slate gray
    }
    return {0.42, 0.48, 0.56};
}

class ProgressStore {
public:
    static std::string make_key(Region r, Category c, const std::string& name) {
        return std::to_string(static_cast<int>(r)) + "|" +
               std::to_string(static_cast<int>(c)) + "|" + name;
    }

    static std::string get_env_var(const char* name) {
#ifdef _MSC_VER
        char* buf = nullptr;
        size_t len = 0;
        if (_dupenv_s(&buf, &len, name) == 0 && buf != nullptr) {
            std::string res(buf);
            std::free(buf);
            return res;
        }
        return {};
#else
        const char* val = std::getenv(name);
        return val ? std::string(val) : std::string{};
#endif
    }

    static std::filesystem::path default_path() {
        namespace fs = std::filesystem;
        std::string xdg = get_env_var("XDG_DATA_HOME");
        fs::path base;
        if (!xdg.empty()) {
            base = fs::path(xdg);
        } else {
#ifdef _WIN32
            std::string appdata = get_env_var("APPDATA");
            if (!appdata.empty()) {
                base = fs::path(appdata);
            } else {
                std::string home = get_env_var("USERPROFILE");
                base = !home.empty() ? fs::path(home) : fs::current_path();
            }
#else
            std::string home = get_env_var("HOME");
            base = !home.empty() ? fs::path(home) / ".local" / "share" : fs::current_path();
#endif
        }
        return base / "mistopis" / "progress.tsv";
    }

    const ItemProgress* get(Region r, Category c, const std::string& name) const {
        auto it = data_.find(make_key(r, c, name));
        return it == data_.end() ? nullptr : &it->second;
    }

    void record(Region r, Category c, const std::string& name, bool is_correct, bool used_hint = false) {
        auto& p = data_[make_key(r, c, name)];
        p.last_seen = static_cast<std::int64_t>(std::time(nullptr));
        if (is_correct) {
            p.correct++;
            if (!used_hint) {
                p.mastery = std::min(5, p.mastery + 1);
            } else if (p.mastery == 0) {
                p.mastery = 1;
            }
        } else {
            p.wrong++;
            p.mastery = std::max(0, p.mastery - 1);
        }
    }

    void clear_region(Region r) {
        std::string prefix = std::to_string(static_cast<int>(r)) + "|";
        for (auto it = data_.begin(); it != data_.end();) {
            if (it->first.rfind(prefix, 0) == 0) it = data_.erase(it);
            else ++it;
        }
    }

    // Priority score for smart practice: higher = needs more practice
    double priority_score(Region r, Category c, const std::string& name) const {
        const ItemProgress* p = get(r, c, name);
        if (!p || p->total() == 0) return 50.0; // unseen items get high priority
        // Weak items with high wrong count get highest priority
        double err_rate = static_cast<double>(p->wrong) / static_cast<double>(p->total());
        return 100.0 * err_rate + std::max(0, 5 - p->mastery) * 12.0;
    }

    bool load(const std::filesystem::path& path) {
        data_.clear();
        std::ifstream in(path);
        if (!in.is_open()) return false;
        std::string line;
        while (std::getline(in, line)) {
            if (line.empty() || line[0] == '#') continue;
            std::istringstream iss(line);
            std::string key;
            ItemProgress p{};
            if (std::getline(iss, key, '\t') && (iss >> p.correct >> p.wrong >> p.mastery >> p.last_seen)) {
                p.mastery = std::clamp(p.mastery, 0, 5);
                data_[key] = p;
            }
        }
        return true;
    }

    bool save(const std::filesystem::path& path) const {
        namespace fs = std::filesystem;
        std::error_code ec;
        if (path.has_parent_path()) {
            fs::create_directories(path.parent_path(), ec);
        }
        std::ofstream out(path, std::ios::trunc);
        if (!out.is_open()) return false;
        out << "# key\tcorrect\twrong\tmastery\tlast_seen\n";
        for (const auto& [key, p] : data_) {
            out << key << '\t' << p.correct << '\t' << p.wrong << '\t'
                << p.mastery << '\t' << p.last_seen << '\n';
        }
        return out.good();
    }

    size_t size() const { return data_.size(); }

private:
    std::unordered_map<std::string, ItemProgress> data_;
};

} // namespace mistopis
