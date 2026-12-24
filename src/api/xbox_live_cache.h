#pragma once

#include "dashboard_account.h"
#include "../app/installation_migration.h"

#include <algorithm>
#include <cstdio>
#include <dirent.h>
#include <fstream>
#include <mutex>
#include <string>
#include <sys/stat.h>
#include <vector>

namespace lunar::api {

// Bounded SD-card snapshots of native Xbox Live JSON and the signed-in
// gamerpic. Failed refreshes keep the previous valid file.
class XboxLiveCache {
public:
    static constexpr size_t kMaxJsonBytes = 512 * 1024;
    static constexpr size_t kMaxImageBytes = 1024 * 1024;
    static constexpr size_t kMaxTotalBytes = 8 * 1024 * 1024;

    explicit XboxLiveCache(std::string dir) : dir_(std::move(dir)) {}

    std::string readJson(const std::string& resource) const {
        if (!validResource(resource)) return {};
        std::lock_guard<std::mutex> lock(mutex_);
        return readFile(pathFor(resource), kMaxJsonBytes);
    }

    bool writeJson(const std::string& resource, const std::string& body) {
        if (!validResource(resource) || body.empty() || body.size() > kMaxJsonBytes) return false;
        if (body.front() != '{' && body.front() != '[') return false;
        std::lock_guard<std::mutex> lock(mutex_);
        if (!ensureDir()) return false;
        if (!writeFile(pathFor(resource), body)) return false;
        pruneLocked();
        return true;
    }

    std::string readImage(const std::string& name = "gamerpic") const {
        if (!validResource(name)) return {};
        std::lock_guard<std::mutex> lock(mutex_);
        auto bytes = readFile(pathFor(name) + ".img", kMaxImageBytes);
        return dashboardSupportedImage(bytes) ? bytes : std::string{};
    }

    bool writeImage(const std::string& bytes, const std::string& name = "gamerpic") {
        if (!validResource(name) || !dashboardSupportedImage(bytes) || bytes.size() > kMaxImageBytes)
            return false;
        std::lock_guard<std::mutex> lock(mutex_);
        if (!ensureDir()) return false;
        if (!writeFile(pathFor(name) + ".img", bytes)) return false;
        pruneLocked();
        return true;
    }

    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        auto* dir = opendir(dir_.c_str());
        if (!dir) return;
        while (auto* item = readdir(dir)) {
            std::string name = item->d_name;
            if (name == "." || name == "..") continue;
            std::remove((dir_ + "/" + name).c_str());
        }
        closedir(dir);
    }

    static bool validResource(const std::string& name) {
        if (name.empty() || name.size() > 48) return false;
        if (name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789-_") != std::string::npos)
            return false;
        return name.find("..") == std::string::npos;
    }

private:
    std::string dir_;
    mutable std::mutex mutex_;

    std::string pathFor(const std::string& resource) const { return dir_ + "/" + resource; }

    bool ensureDir() const {
        return app::ensureDirectory(dir_) || app::isDirectory(dir_);
    }

    static std::string readFile(const std::string& path, size_t limit) {
        std::ifstream in(path, std::ios::binary | std::ios::ate);
        if (!in) in.open(path + ".bak", std::ios::binary | std::ios::ate);
        if (!in) return {};
        const auto size = in.tellg();
        if (size <= 0 || static_cast<size_t>(size) > limit) return {};
        std::string data(static_cast<size_t>(size), '\0');
        in.seekg(0);
        if (!in.read(data.data(), static_cast<std::streamsize>(data.size()))) return {};
        return data;
    }

    static bool writeFile(const std::string& path, const std::string& data) {
        const auto temporary = path + ".tmp";
        const auto backup = path + ".bak";
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out) return false;
        out.write(data.data(), static_cast<std::streamsize>(data.size()));
        out.close();
        if (!out) {
            std::remove(temporary.c_str());
            return false;
        }
        const bool exists = app::existsFile(path);
        if (exists) {
            std::remove(backup.c_str());
            if (std::rename(path.c_str(), backup.c_str()) != 0) {
                std::remove(temporary.c_str());
                return false;
            }
        }
        if (std::rename(temporary.c_str(), path.c_str()) != 0) {
            if (exists) std::rename(backup.c_str(), path.c_str());
            std::remove(temporary.c_str());
            return false;
        }
        std::remove(backup.c_str());
        return true;
    }

    void pruneLocked() const {
        DIR* directory = opendir(dir_.c_str());
        if (!directory) return;
        struct Entry { std::string path; size_t size; time_t modified; };
        std::vector<Entry> entries;
        size_t total = 0;
        while (auto* item = readdir(directory)) {
            if (item->d_name[0] == '.') continue;
            const std::string path = dir_ + "/" + item->d_name;
            struct stat info {};
            if (::stat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode)) continue;
            const size_t size = static_cast<size_t>(info.st_size);
            entries.push_back({path, size, info.st_mtime});
            total += size;
        }
        closedir(directory);
        if (total <= kMaxTotalBytes) return;
        std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
            return a.modified < b.modified;
        });
        const size_t target = kMaxTotalBytes * 3 / 4;
        for (const auto& entry : entries) {
            if (total <= target) break;
            if (std::remove(entry.path.c_str()) == 0) total -= entry.size;
        }
    }
};

inline const char* dashboardCacheResource(AccountPage page) {
    switch (page) {
        case AccountPage::Profile:
        case AccountPage::ProfileDetails: return "profile";
        case AccountPage::Friends:
        case AccountPage::FriendProfiles: return "friends";
        case AccountPage::Achievements: return "achievements";
        default: return nullptr;
    }
}

} // namespace lunar::api
