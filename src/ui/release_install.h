#pragma once
#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdio>
#include <fstream>
#include <string>
#include <sstream>
#include <mutex>
#ifdef __SWITCH__
#include <mbedtls/sha256.h>
#include <mbedtls/version.h>
#else
#include <openssl/sha.h>
#endif

namespace lunar::ui {
inline constexpr size_t kMaxReleaseBytes = 40 * 1024 * 1024;
inline bool stableReleaseTag(const std::string& tag) {
    if (tag.size()<6 || tag.size()>18 || tag.front()!='v') return false;
    int dots=0, digits=0;
    for (size_t i=1; i<tag.size(); ++i) {
        if (tag[i]=='.' && digits) { ++dots; digits=0; }
        else if (tag[i]>='0' && tag[i]<='9' && digits<4) ++digits;
        else return false;
    }
    return dots==2 && digits;
}

inline std::string digestHex(const unsigned char* digest) {
    constexpr char hex[]="0123456789abcdef";
    std::string out;
    for (size_t i=0;i<32;++i) { auto b=digest[i]; out+=hex[b>>4]; out+=hex[b&15]; }
    return out;
}

inline std::string nroDigest(const std::string& bytes) {
    unsigned char digest[32]{};
    auto* data=reinterpret_cast<const unsigned char*>(bytes.data());
#ifdef __SWITCH__
#if MBEDTLS_VERSION_MAJOR >= 3
    if (mbedtls_sha256(data, bytes.size(), digest, 0)!=0) return {};
#else
    if (mbedtls_sha256_ret(data, bytes.size(), digest, 0)!=0) return {};
#endif
#else
    if (!SHA256(data, bytes.size(), digest)) return {};
#endif
    return digestHex(digest);
}

// Only accept one unambiguous digest for the exact NRO asset, independent of line order.
inline std::string releaseExpectedDigest(const std::string& sums) {
    if (sums.empty() || sums.size()>4096) return {};
    std::istringstream input(sums);
    std::string line, found;
    while (std::getline(input,line)) {
        if (!line.empty() && line.back()=='\r') line.pop_back();
        if (line.size()!=77 || line.substr(64)!="  LunarNX.nro") {
            if (line.size()!=77 || line.substr(64)!=" *LunarNX.nro") continue;
        }
        auto hash=line.substr(0,64);
        if (!std::all_of(hash.begin(),hash.end(),[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');}) || !found.empty()) return {};
        found=hash;
    }
    return found;
}

inline bool verifyRelease(const std::string& bytes, const std::string& sums) {
    if (bytes.size()<0x80 || bytes.size()>kMaxReleaseBytes || bytes.compare(16,4,"NRO0")!=0) return false;
    auto hash=releaseExpectedDigest(sums);
    return !hash.empty() && nroDigest(bytes)==hash;
}

// Read/hash the staged file with a fixed-size stack buffer; do not allocate a second NRO.
inline bool verifyStagedRelease(const std::string& stage, const std::string& expected) {
    if (expected.size()!=64) return false;
    std::ifstream in(stage,std::ios::binary);
    if (!in) return false;
    std::array<unsigned char, 16384> block{};
    unsigned char digest[32]{};
#ifdef __SWITCH__
    mbedtls_sha256_context ctx;
    mbedtls_sha256_init(&ctx);
#if MBEDTLS_VERSION_MAJOR >= 3
    bool ok=mbedtls_sha256_starts(&ctx,0)==0;
    auto update=[&](size_t n){return mbedtls_sha256_update(&ctx,block.data(),n)==0;};
    auto finish=[&]{return mbedtls_sha256_finish(&ctx,digest)==0;};
#else
    bool ok=mbedtls_sha256_starts_ret(&ctx,0)==0;
    auto update=[&](size_t n){return mbedtls_sha256_update_ret(&ctx,block.data(),n)==0;};
    auto finish=[&]{return mbedtls_sha256_finish_ret(&ctx,digest)==0;};
#endif
#else
    SHA256_CTX ctx;
    bool ok=SHA256_Init(&ctx)==1;
    auto update=[&](size_t n){return SHA256_Update(&ctx,block.data(),n)==1;};
    auto finish=[&]{return SHA256_Final(digest,&ctx)==1;};
#endif
    size_t total=0;
    while (ok && in) {
        in.read(reinterpret_cast<char*>(block.data()),block.size());
        auto n=static_cast<size_t>(in.gcount());
        if (!n) break;
        if (total==0 && (n<0x80 || std::string(reinterpret_cast<char*>(block.data()+16),4)!="NRO0")) { ok=false; break; }
        if (n>kMaxReleaseBytes-total || !update(n)) { ok=false; break; }
        total+=n;
    }
    ok=ok && !in.bad() && in.eof() && total>=0x80 && finish();
#ifdef __SWITCH__
    mbedtls_sha256_free(&ctx);
#endif
    return ok && digestHex(digest)==expected;
}

enum class ReleaseReplace { Installed, OriginalMissing, RetryOnExit, RollbackFailed };
inline ReleaseReplace replaceStagedRelease(const std::string& path) {
    const auto stage=path+".new", backup=path+".bak";
    // Never remove the rollback file if the original or staged file is missing.
    if (!std::ifstream(path,std::ios::binary) || !std::ifstream(stage,std::ios::binary))
        return ReleaseReplace::OriginalMissing;
    if (std::remove(backup.c_str())!=0 && errno!=ENOENT) return ReleaseReplace::RetryOnExit;
    if (std::rename(path.c_str(),backup.c_str())!=0) return ReleaseReplace::RetryOnExit;
    if (std::rename(stage.c_str(),path.c_str())==0) return ReleaseReplace::Installed;
    return std::rename(backup.c_str(),path.c_str())==0
        ? ReleaseReplace::RetryOnExit : ReleaseReplace::RollbackFailed;
}

// Used by host tests and compatibility callers.
inline bool installRelease(const std::string& path, const std::string& bytes, const std::string& sums) {
    if (!verifyRelease(bytes,sums) || !std::ifstream(path,std::ios::binary)) return false;
    const auto stage=path+".new";
    std::ofstream out(stage,std::ios::binary|std::ios::trunc);
    out.write(bytes.data(),bytes.size());
    out.close();
    const bool ok=out.good() && verifyStagedRelease(stage,releaseExpectedDigest(sums)) &&
        replaceStagedRelease(path)==ReleaseReplace::Installed;
    if (!ok) std::remove(stage.c_str());
    return ok;
}

// State is process-lifetime: only an already-verified download can be retried
// after the normal UI/network shutdown releases the NRO's RomFS file handle.
struct PendingRelease { std::string path, digest; };
inline std::mutex& releaseInstallMutex() { static auto* mutex=new std::mutex; return *mutex; }
// The UI explicitly requests a relaunch; main performs it only after shutdown
// and after any deferred replacement has succeeded.
inline std::string& releaseRestartPath() {
    static auto* path=new std::string;
    return *path;
}
inline PendingRelease& pendingRelease() {
    static auto* pending=new PendingRelease;
    return *pending;
}
}
