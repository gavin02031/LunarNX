#pragma once
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <string>
#include <sys/stat.h>
#include <vector>

namespace lunar::app {
inline bool isDirectory(const std::string& path) {
    struct stat st{};
    return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}
inline bool existsFile(const std::string& path) {
    struct stat st{};
    return stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}
inline bool ensureDirectory(const std::string& path) {
    return isDirectory(path) || (mkdir(path.c_str(), 0777) == 0 && isDirectory(path));
}
inline bool migrationDataFile(std::string name) {
    if (name.size() > 4 && name.substr(name.size()-4)==".bak") name.resize(name.size()-4);
    for (const char* known : {"config.json","token.json","appearance.txt","library_prefs.txt",
         "favorites.txt","play_later.txt","wallpaper.png","wallpaper.jpg","device_id.txt",
         "xcloud_library_cache.json","xcloud_titles.json","xbox_console_cache.json",
         "xbox_ice_preferences.json","ps_credentials.json","psn_token.json",
         "ps_console_cache.json","ps_route_preferences.json","psn_callback.txt"})
        if (name == known) return true;
    return name.rfind("dashboard85-",0)==0 && name.size()>16 &&
        name.substr(name.size()-4)==".txt" &&
        name.substr(12,name.size()-16).find_first_not_of("0123456789abcdefABCDEF")==std::string::npos;
}
// Bounded copy and byte comparison, with no overwrite of an existing destination.
inline bool copyMigrationFile(const std::string& source, const std::string& target, size_t limit,
                              bool nro=false) {
    if (existsFile(target)) return false;
    auto temp=target+".migration-copy";
    std::ifstream in(source,std::ios::binary);
    if (!in) return false;
    std::ofstream out(temp,std::ios::binary|std::ios::trunc);
    std::array<char,16384> buf{}, check{};
    size_t total=0;
    bool ok=out.good();
    while (ok && in) {
        in.read(buf.data(),buf.size());
        const size_t n=static_cast<size_t>(in.gcount());
        if (!n) break;
        if (n>limit-total || (nro && total==0 && (n<128 || std::memcmp(buf.data()+16,"NRO0",4)))) { ok=false; break; }
        out.write(buf.data(),n); total+=n; ok=out.good();
    }
    out.close();
    ok=ok && !in.bad() && in.eof() && out.good() && (!nro || total>=128);
    in.clear(); in.seekg(0);
    std::ifstream verify(temp,std::ios::binary);
    size_t checked=0;
    while (ok && checked<total) {
        const auto n=std::min(buf.size(), total-checked);
        in.read(buf.data(),n); verify.read(check.data(),n);
        ok=in.gcount()==static_cast<std::streamsize>(n) && verify.gcount()==static_cast<std::streamsize>(n)
            && std::memcmp(buf.data(),check.data(),n)==0;
        checked+=n;
    }
    ok=ok && verify && verify.peek()==std::char_traits<char>::eof() && !existsFile(target);
    verify.close(); in.close();
    if (ok && std::rename(temp.c_str(),target.c_str())==0) return true;
    std::remove(temp.c_str()); return false;
}
inline bool migrationFiles(const std::string& dir, std::vector<std::string>& names) {
    DIR* d=opendir(dir.c_str());
    if (!d) return false;
    bool ok=true;
    for (;;) {
        errno=0;
        auto* entry=readdir(d);
        if (!entry) { ok=errno==0; break; }
        std::string name=entry->d_name;
        if (migrationDataFile(name)) {
            if (!existsFile(dir+"/"+name)) { ok=false; break; }
            names.push_back(name);
        }
    }
    closedir(d); return ok;
}
// Stage account and settings together; old installation remains untouched.
// A failed migration continues using the old root, and retries on next launch.
inline std::string migrateDataRoot(const std::string& legacy, const std::string& install) {
    const auto target=install+"/data", stage=install+"/data.migrating";
    if (isDirectory(target)) return target;
    if (!ensureDirectory(install) || !ensureDirectory(stage)) return legacy;
    std::vector<std::string> stale;
    if (!migrationFiles(stage,stale)) return legacy;
    for (const auto& name:stale) if (std::remove((stage+"/"+name).c_str())!=0) return legacy;
    std::vector<std::string> files;
    if (isDirectory(legacy) && !migrationFiles(legacy,files)) return legacy;
    for (const auto& name:files) {
        // Caches and artwork may be large; regenerate rather than risking login migration.
        if (name=="xcloud_library_cache.json" || name=="xcloud_titles.json") continue;
        if (!copyMigrationFile(legacy+"/"+name,stage+"/"+name,32*1024*1024)) return legacy;
    }
    return std::rename(stage.c_str(),target.c_str())==0 ? target : legacy;
}
inline std::string& dataRootStorage() {
    static std::string root="sdmc:/switch/LunarNX";
    return root;
}
inline const std::string& dataRoot() { return dataRootStorage(); }
inline std::string dataPath(const char* name) { return dataRoot()+"/"+name; }
inline std::string& preferredUpdatePathStorage() {
    static std::string path;
    return path;
}
inline std::string preferredUpdatePath(const std::string& running) {
    return preferredUpdatePathStorage().empty() ? running : preferredUpdatePathStorage();
}
inline void initializeInstallation(const std::string& running) {
    const std::string legacy="sdmc:/switch/LunarNX", install="sdmc:/switch/Xphere";
    dataRootStorage()=migrateDataRoot(legacy,install);
    if (running==legacy+"/LunarNX.nro" && isDirectory(install) &&
        !existsFile(install+"/Xphere.nro"))
        copyMigrationFile(running,install+"/Xphere.nro",40*1024*1024,true);
    if (running==legacy+"/LunarNX.nro" && existsFile(install+"/Xphere.nro")) {
        // Only switch update destination when a recognizable executable exists.
        std::ifstream in(install+"/Xphere.nro",std::ios::binary);
        char header[128]{};
        if (in.read(header,sizeof(header)) && std::memcmp(header+16,"NRO0",4)==0)
            preferredUpdatePathStorage()=install+"/Xphere.nro";
    }
}
} // namespace lunar::app
