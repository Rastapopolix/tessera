/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
// User drum samples, the plugin's side: see samples.h
#include "samples.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>

namespace fs = std::filesystem;

namespace samples
{
namespace
{
std::string lower(std::string s)
{
    for (char &c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}
std::string ext_of(const std::string &path)
{
    size_t slash = path.find_last_of("/\\"), dot = path.find_last_of('.');
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return "";
    return lower(path.substr(dot + 1));
}
uint32_t le16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
uint32_t le32(const uint8_t *p) { return le16(p) | le16(p + 2) << 16; }
uint32_t be16(const uint8_t *p) { return (uint32_t)p[0] << 8 | (uint32_t)p[1]; }
uint32_t be32(const uint8_t *p) { return be16(p) << 16 | be16(p + 2); }

// one sample of a frame as -1..1: bits 8 (unsigned in WAV, signed in AIFF), 16, 24, 32 integer, 32 or 64 float; big:
// big-endian bytes
double sample_at(const uint8_t *p, int bits, bool fl, bool big, bool u8)
{
    const int nb = bits / 8;
    uint8_t b[8];
    for (int i = 0; i < nb; i++) b[i] = big ? p[nb - 1 - i] : p[i];   // (little-endian from here)
    if (fl)
    {
        if (bits == 32) { float f; std::memcpy(&f, b, 4); return std::isfinite(f) ? f : 0.0; }
        double d; std::memcpy(&d, b, 8);
        return std::isfinite(d) ? d : 0.0;
    }
    if (bits == 8) return u8 ? ((int)b[0] - 128) / 128.0 : (int8_t)b[0] / 128.0;
    if (bits == 16) return (int16_t)(b[0] | b[1] << 8) / 32768.0;
    if (bits == 24)
    {
        int32_t v = (int32_t)((uint32_t)b[0] << 8 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 24) >> 8;
        return v / 8388608.0;
    }
    int32_t v = (int32_t)((uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24);
    return v / 2147483648.0;
}

// frames of interleaved samples to mono at the file's rate, then to rate (a 4-point Hermite read, as eng_drum.c's pads
// play), at most MAX_SECONDS
void to_out(const uint8_t *d, size_t frames, int ch, int bits, bool fl, bool big, bool u8, double from, uint32_t rate,
            std::vector<int16_t> &out)
{
    const size_t fb = (size_t)ch * (size_t)(bits / 8);
    const size_t keep = std::min(frames, (size_t)(from * MAX_SECONDS) + 4);
    std::vector<float> mono(keep);
    for (size_t i = 0; i < keep; i++)
    {
        double s = 0;
        for (int c = 0; c < ch; c++) s += sample_at(d + i * fb + (size_t)c * (size_t)(bits / 8), bits, fl, big, u8);
        mono[i] = (float)(s / ch);
    }
    const double step = from / rate;
    size_t n = keep ? (size_t)((double)(keep - 1) / step) + 1 : 0;
    n = std::min(n, (size_t)rate * MAX_SECONDS);
    out.resize(n);
    auto at = [&](long i) { return i < 0 ? mono[0] : i >= (long)keep ? 0.0f : mono[(size_t)i]; };
    for (size_t k = 0; k < n; k++)
    {
        double pos = (double)k * step;
        long i = (long)pos;
        float f = (float)(pos - (double)i), y0 = at(i - 1), y1 = at(i), y2 = at(i + 1), y3 = at(i + 2);
        float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        float y = step == 1.0 ? y1 : ((c3 * f + c2) * f + c1) * f + y1;
        long v = std::lround(y * 32767.0f);
        out[k] = (int16_t)(v < -32768 ? -32768 : v > 32767 ? 32767 : v);
    }
}

bool decode_wav(const uint8_t *b, size_t n, uint32_t rate, std::vector<int16_t> &out, std::string &err)
{
    int fmt = 0, ch = 0, bits = 0;
    uint32_t sr = 0;
    const uint8_t *data = nullptr;
    size_t dlen = 0;
    for (size_t p = 12; p + 8 <= n;)
    {
        uint32_t len = le32(b + p + 4);
        const uint8_t *c = b + p + 8;
        size_t avail = std::min((size_t)len, n - p - 8);
        if (!std::memcmp(b + p, "fmt ", 4) && avail >= 16)
        {
            fmt = (int)le16(c), ch = (int)le16(c + 2), sr = le32(c + 4), bits = (int)le16(c + 14);
            if (fmt == 0xFFFE && avail >= 26) fmt = (int)le16(c + 24);   // (WAVE_FORMAT_EXTENSIBLE: its sub-format)
        }
        else if (!std::memcmp(b + p, "data", 4))
            data = c, dlen = avail;
        p += 8 + (size_t)len + (len & 1);
    }
    if (!data || !ch || !sr) { err = "NOT A WAV I CAN READ"; return false; }
    const bool fl = fmt == 3;
    if (!(fmt == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32)) && !(fl && (bits == 32 || bits == 64)))
    {
        err = "WAV: " + std::to_string(bits) + "-BIT TYPE " + std::to_string(fmt) + " NOT READ";
        return false;
    }
    to_out(data, dlen / ((size_t)ch * (size_t)(bits / 8)), ch, bits, fl, false, true, sr, rate, out);
    return true;
}

double ext80(const uint8_t *p)   // AIFF's sample rate: an 80-bit IEEE extended
{
    int e = (int)((p[0] & 0x7F) << 8 | p[1]) - 16383 - 63;
    uint64_t m = 0;
    for (int i = 0; i < 8; i++) m = m << 8 | p[2 + i];
    return std::ldexp((double)m, e) * ((p[0] & 0x80) ? -1 : 1);
}

bool decode_aiff(const uint8_t *b, size_t n, bool aifc, uint32_t rate, std::vector<int16_t> &out, std::string &err)
{
    int ch = 0, bits = 0;
    double sr = 0;
    bool fl = false, little = false;
    const uint8_t *data = nullptr;
    size_t dlen = 0;
    for (size_t p = 12; p + 8 <= n;)
    {
        uint32_t len = be32(b + p + 4);
        const uint8_t *c = b + p + 8;
        size_t avail = std::min((size_t)len, n - p - 8);
        if (!std::memcmp(b + p, "COMM", 4) && avail >= 18)
        {
            ch = (int)be16(c), bits = (int)be16(c + 6), sr = ext80(c + 8);
            if (aifc && avail >= 22)
            {
                std::string comp(reinterpret_cast<const char *>(c + 18), 4);
                if (comp == "sowt") little = true;
                else if (comp == "fl32" || comp == "FL32") fl = true, bits = 32;
                else if (comp == "fl64" || comp == "FL64") fl = true, bits = 64;
                else if (comp != "NONE" && comp != "twos") { err = "AIFC " + comp + " NOT READ"; return false; }
            }
        }
        else if (!std::memcmp(b + p, "SSND", 4) && avail >= 8)
        {
            uint32_t off = be32(c);
            if (8 + (size_t)off <= avail) data = c + 8 + off, dlen = avail - 8 - off;
        }
        p += 8 + (size_t)len + (len & 1);
    }
    if (!data || !ch || !(sr > 0)) { err = "NOT AN AIFF I CAN READ"; return false; }
    if (!fl && bits != 8 && bits != 16 && bits != 24 && bits != 32) { err = "AIFF: " + std::to_string(bits) + "-BIT NOT READ"; return false; }
    to_out(data, dlen / ((size_t)ch * (size_t)(bits / 8)), ch, bits, fl, !little, false, sr, rate, out);
    return true;
}

struct Entry { std::weak_ptr<const std::vector<int16_t>> data; uint32_t size = 0, hash = 0; };
std::mutex cache_lock;
std::map<std::string, Entry> cache;
}

const char *lane_name(int lane)
{
    static const char *const N[LANES] = {"KICK", "SNARE", "CLAP", "HAT C", "HAT O", "TOM", "RIM", "BELL"};
    return lane >= 0 && lane < LANES ? N[lane] : "";
}

bool is_audio(const std::string &path)
{
    std::string e = ext_of(path);
    return e == "wav" || e == "wave" || e == "aif" || e == "aiff" || e == "aifc";
}

bool droppable(const std::string &path)
{
    std::error_code ec;
    return is_audio(path) || fs::is_directory(fs::u8path(path), ec);
}

std::string stem(const std::string &path)
{
    size_t slash = path.find_last_of("/\\");
    std::string s = slash == std::string::npos ? path : path.substr(slash + 1);
    size_t dot = s.find_last_of('.');
    return dot == std::string::npos || dot == 0 ? s : s.substr(0, dot);
}

bool decode(const uint8_t *b, size_t n, uint32_t rate, std::vector<int16_t> &out, std::string &err)
{
    out.clear();
    if (!rate) { err = "NO RATE"; return false; }
    if (n >= 12 && !std::memcmp(b, "RIFF", 4) && !std::memcmp(b + 8, "WAVE", 4)) return decode_wav(b, n, rate, out, err);
    if (n >= 12 && !std::memcmp(b, "FORM", 4) && (!std::memcmp(b + 8, "AIFF", 4) || !std::memcmp(b + 8, "AIFC", 4)))
        return decode_aiff(b, n, !std::memcmp(b + 8, "AIFC", 4), rate, out, err);
    err = "NOT A WAV OR AIFF";
    return false;
}

uint32_t hash_of(const uint8_t *b, size_t n)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 16777619u;
    return h;
}

Data load(const std::string &path, uint32_t rate, std::string &err, uint32_t *fsize, uint32_t *fhash)
{
    std::error_code ec;
    const fs::path fp = fs::u8path(path);
    const uintmax_t size = fs::file_size(fp, ec);
    if (ec || size == 0 || size > (uintmax_t)512 << 20) { err = ec ? "CAN'T READ " + stem(path) : "TOO BIG: " + stem(path); return nullptr; }
    auto t = fs::last_write_time(fp, ec).time_since_epoch().count();
    const std::string key = path + "|" + std::to_string(size) + "|" + std::to_string((long long)t) + "|" + std::to_string(rate);
    {
        std::lock_guard<std::mutex> g(cache_lock);
        auto it = cache.find(key);
        if (it != cache.end())
            if (Data d = it->second.data.lock())
            {
                if (fsize) *fsize = it->second.size;
                if (fhash) *fhash = it->second.hash;
                return d;
            }
    }
    std::ifstream f(fp, std::ios::binary);
    std::vector<uint8_t> bytes((size_t)size);
    if (!f.read(reinterpret_cast<char *>(bytes.data()), (std::streamsize)size)) { err = "CAN'T READ " + stem(path); return nullptr; }
    auto v = std::make_shared<std::vector<int16_t>>();
    if (!decode(bytes.data(), bytes.size(), rate, *v, err)) return nullptr;
    if (v->empty()) { err = "EMPTY: " + stem(path); return nullptr; }
    Data d = v;
    const uint32_t h = hash_of(bytes.data(), bytes.size());
    if (fsize) *fsize = (uint32_t)size;
    if (fhash) *fhash = h;
    std::lock_guard<std::mutex> g(cache_lock);
    for (auto it = cache.begin(); it != cache.end();)   // (the ones no pad holds any more)
        it = it->second.data.expired() ? cache.erase(it) : std::next(it);
    cache[key].data = d, cache[key].size = (uint32_t)size, cache[key].hash = h;
    return d;
}

std::string ref_of(const std::string &path, const std::string &folder, size_t room)
{
    std::error_code ec;
    if (!folder.empty())
    {
        fs::path rel = fs::u8path(path).lexically_normal().lexically_relative(fs::u8path(folder).lexically_normal());
        std::string r = rel.generic_u8string();
        if (!rel.empty() && r.rfind("..", 0) != 0 && !rel.is_absolute() && r.size() < room) return r;
    }
    if (path.size() < room) return path;
    std::string n = fs::u8path(path).filename().u8string();
    return n.size() < room ? n : n.substr(n.size() - (room - 1));
}

std::string find(const std::string &ref, uint32_t size, const std::string &folder)
{
    std::error_code ec;
    auto fits = [&](const fs::path &p) {
        return fs::is_regular_file(p, ec) && (!size || fs::file_size(p, ec) == size);
    };
    if (ref.empty()) return "";
    const fs::path r = fs::u8path(ref);
    if (r.is_absolute() && fits(r)) return r.u8string();
    if (!folder.empty() && !r.is_absolute() && fits(fs::u8path(folder) / r)) return (fs::u8path(folder) / r).u8string();
    if (folder.empty() || !fs::is_directory(fs::u8path(folder), ec)) return "";
    const std::string name = lower(r.filename().u8string());
    size_t seen = 0;   // (a name and size anywhere in the folder; at most so many files looked at)
    for (auto it = fs::recursive_directory_iterator(fs::u8path(folder), fs::directory_options::skip_permission_denied, ec);
         !ec && it != fs::recursive_directory_iterator() && seen < 50000; it.increment(ec), seen++)
        if (lower(it->path().filename().u8string()) == name && fits(it->path())) return it->path().u8string();
    return "";
}

size_t cached()
{
    std::lock_guard<std::mutex> g(cache_lock);
    size_t n = 0;
    for (auto &e : cache) n += !e.second.data.expired();
    return n;
}

/* TSMP's body: version 1, the samples (u16 count; each: rate u32, length u32, its 16-bit values little-endian), then
 * the pads (u8 count; each: track, lane, its sample's index u16) */
std::vector<uint8_t> pack_embedded(const std::vector<Embedded> &pads, size_t cap)
{
    std::vector<const Embedded *> uniq;
    std::vector<uint16_t> idx;
    for (const Embedded &e : pads)
    {
        if (!e.data) continue;
        size_t k = 0;
        while (k < uniq.size() && uniq[k]->data != e.data) k++;
        if (k == uniq.size()) uniq.push_back(&e);
        idx.push_back((uint16_t)k);
    }
    if (uniq.empty() || uniq.size() > 0xFFFF || idx.size() > 255) return {};
    size_t total = 1 + 2 + 1 + idx.size() * 4;
    for (const Embedded *u : uniq) total += 8 + u->data->size() * 2;
    if (total > cap) return {};
    std::vector<uint8_t> b;
    b.reserve(total);
    auto u32 = [&](uint32_t v) { for (int i = 0; i < 4; i++) b.push_back((uint8_t)(v >> (8 * i))); };
    b.push_back(1);
    b.push_back((uint8_t)uniq.size()), b.push_back((uint8_t)(uniq.size() >> 8));
    for (const Embedded *u : uniq)
    {
        u32(u->rate), u32((uint32_t)u->data->size());
        for (int16_t v : *u->data) b.push_back((uint8_t)v), b.push_back((uint8_t)((uint16_t)v >> 8));
    }
    b.push_back((uint8_t)idx.size());
    size_t i = 0;
    for (const Embedded &e : pads)
        if (e.data)
            b.push_back((uint8_t)e.track), b.push_back((uint8_t)(e.lane | e.layer << 4)), b.push_back((uint8_t)idx[i]),
                b.push_back((uint8_t)(idx[i] >> 8)), i++;
    return b;
}

bool unpack_embedded(const uint8_t *b, size_t n, std::vector<Embedded> &pads)
{
    pads.clear();
    size_t p = 0;
    auto u32 = [&](size_t at) { return (uint32_t)b[at] | (uint32_t)b[at + 1] << 8 | (uint32_t)b[at + 2] << 16 | (uint32_t)b[at + 3] << 24; };
    if (n < 4 || b[0] != 1) return false;
    const size_t ns = b[1] | (size_t)b[2] << 8;
    p = 3;
    std::vector<std::pair<uint32_t, Data>> smp;
    for (size_t k = 0; k < ns; k++)
    {
        if (p + 8 > n) return false;
        const uint32_t rate = u32(p), len = u32(p + 4);
        p += 8;
        if (len > (n - p) / 2) return false;
        auto v = std::make_shared<std::vector<int16_t>>(len);
        for (uint32_t i = 0; i < len; i++) (*v)[i] = (int16_t)(b[p + 2 * i] | b[p + 2 * i + 1] << 8);
        p += 2 * (size_t)len;
        smp.push_back({rate, v});
    }
    if (p >= n) return false;
    const size_t np = b[p++];
    if (p + np * 4 != n) return false;
    for (size_t k = 0; k < np; k++, p += 4)
    {
        const size_t i = b[p + 2] | (size_t)b[p + 3] << 8;
        if (i >= smp.size() || b[p] >= 8 || (b[p + 1] & 15) >= LANES || b[p + 1] >> 4 >= LAYERS) { pads.clear(); return false; }
        pads.push_back({b[p], b[p + 1] & 15, smp[i].first, smp[i].second, b[p + 1] >> 4});
    }
    return true;
}

int lane_of(const std::string &path)
{
    // the name's words: letters only, split at anything else ("BD_808-01" -> bd), each a token
    std::string s = lower(stem(path));
    std::vector<std::string> words;
    std::string w;
    for (char c : s + " ")
        if (std::isalpha((unsigned char)c)) w += c;
        else if (!w.empty()) words.push_back(w), w.clear();
    struct Rule { int lane; const char *exact[4]; const char *part[5]; };   // (each list ends at a null)
    // in this order: an open hat before a closed one (HAT C's "hat" alone), then the rest
    static const Rule R[] = {
        {4, {"ohh", "oh", nullptr}, {"open", nullptr}},
        {3, {"chh", "ch", "hh", nullptr}, {"closed", "hat", nullptr}},
        {0, {"bd", "kik", nullptr}, {"kick", nullptr}},
        {1, {"sd", "snr", nullptr}, {"snare", nullptr}},
        {2, {"cp", nullptr}, {"clap", nullptr}},
        {5, {"lt", "mt", "ht", nullptr}, {"tom", nullptr}},
        {6, {"rs", nullptr}, {"rim", "stick", "side", nullptr}},
        {7, {"cb", nullptr}, {"bell", "cow", "perc", "shaker", nullptr}},
    };
    for (const Rule &r : R)
        for (const std::string &t : words)
        {
            for (int i = 0; r.exact[i]; i++)
                if (t == r.exact[i]) return r.lane;
            for (int i = 0; r.part[i]; i++)
                if (t.find(r.part[i]) != std::string::npos) return r.lane;
        }
    return -1;
}

std::vector<std::string> expand(const std::vector<std::string> &paths)
{
    std::vector<std::string> files;
    for (const std::string &p : paths)
    {
        std::error_code ec;
        const fs::path fp = fs::u8path(p);
        if (fs::is_directory(fp, ec))
        {
            for (const auto &e : fs::directory_iterator(fp, ec))
                if (e.is_regular_file(ec) && is_audio(e.path().u8string())) files.push_back(e.path().u8string());
        }
        else if (is_audio(p))
            files.push_back(p);
    }
    std::sort(files.begin(), files.end(), [](const std::string &a, const std::string &b) {
        std::string x = lower(stem(a)), y = lower(stem(b));
        return x != y ? x < y : a < b;
    });
    files.erase(std::unique(files.begin(), files.end()), files.end());
    return files;
}

std::array<int, LANES> assign(const std::vector<std::string> &files)
{
    std::array<int, LANES> got;
    got.fill(-1);
    std::vector<bool> used(files.size(), false);
    for (size_t i = 0; i < files.size(); i++)
    {
        int l = lane_of(files[i]);
        if (l >= 0 && got[(size_t)l] < 0) got[(size_t)l] = (int)i, used[i] = true;
    }
    size_t next = 0;
    for (int l = 0; l < LANES; l++)
        if (got[(size_t)l] < 0)
        {
            while (next < files.size() && used[next]) next++;
            if (next < files.size()) got[(size_t)l] = (int)next, used[next] = true;
        }
    return got;
}
std::array<std::vector<int>, LANES> assign_layers(const std::vector<std::string> &files)
{
    std::array<std::vector<int>, LANES> got;
    std::vector<bool> used(files.size(), false);
    for (size_t i = 0; i < files.size(); i++)
    {
        int l = lane_of(files[i]);
        if (l >= 0 && got[(size_t)l].size() < LAYERS) got[(size_t)l].push_back((int)i), used[i] = true;
        else if (l >= 0) used[i] = true;   // (a lane full: left out, not moved to another)
    }
    size_t next = 0;
    for (int l = 0; l < LANES; l++)
        if (got[(size_t)l].empty())
        {
            while (next < files.size() && used[next]) next++;
            if (next < files.size()) got[(size_t)l].push_back((int)next), used[next] = true;
        }
    return got;
}
std::string kit_dir(const std::string &tsp_path)
{
    fs::path p = fs::u8path(tsp_path);
    p.replace_extension(".samples");
    return p.u8string();
}

std::vector<uint8_t> wav_bytes(const int16_t *s, size_t n, uint32_t rate)
{
    std::vector<uint8_t> b;
    auto u32 = [&](uint32_t v) { for (int i = 0; i < 4; i++) b.push_back((uint8_t)(v >> (8 * i))); };
    auto u16 = [&](uint16_t v) { b.push_back((uint8_t)v), b.push_back((uint8_t)(v >> 8)); };
    const uint32_t data = (uint32_t)(n * 2);
    b.insert(b.end(), {'R', 'I', 'F', 'F'}), u32(36 + data);
    b.insert(b.end(), {'W', 'A', 'V', 'E', 'f', 'm', 't', ' '}), u32(16);
    u16(1), u16(1), u32(rate), u32(rate * 2), u16(2), u16(16);   // (PCM, mono, 16-bit)
    b.insert(b.end(), {'d', 'a', 't', 'a'}), u32(data);
    for (size_t i = 0; i < n; i++) u16((uint16_t)s[i]);
    return b;
}

int save_kit(const std::vector<KitFile> &files, const std::string &dir, const std::string &folder, std::string &err)
{
    std::error_code ec;
    const fs::path root = fs::u8path(dir);
    std::map<std::string, std::string> done;   // (ref: where it went)
    int n = 0;
    for (const KitFile &f : files)
    {
        if (f.ref.empty() || done.count(f.ref)) continue;
        fs::path rel = fs::u8path(f.ref);
        bool plain = !rel.is_absolute() && !rel.has_root_name();
        for (const fs::path &part : rel) plain = plain && part != ".." && part != ".";
        if (!plain) rel = rel.filename();   // (a whole path, or one that would leave the folder: its name alone)
        if (rel.empty()) continue;
        fs::path to = root / rel;
        for (int k = 2; k < 100; k++)   // (a name another ref took this save: a numbered sub-folder)
        {
            bool taken = false;
            for (const auto &d : done) taken = taken || d.second == to.u8string();
            if (!taken) break;
            to = root / std::to_string(k) / rel;
        }
        if (!fs::create_directories(to.parent_path(), ec) && ec)
        {
            err = "CANNOT MAKE " + root.filename().u8string();
            return -1;
        }
        const std::string from = find(f.ref, f.size, folder);
        bool ok = false;
        if (!from.empty())
        {
            if (fs::exists(to, ec) && fs::equivalent(fs::u8path(from), to, ec)) ok = true;   // (already there)
            else ok = fs::copy_file(fs::u8path(from), to, fs::copy_options::overwrite_existing, ec);
        }
        else if (f.data && f.rate)   // (its file gone: the sample as played)
        {
            std::vector<uint8_t> b = wav_bytes(f.data->data(), f.data->size(), f.rate);
            std::ofstream o(to, std::ios::binary | std::ios::trunc);
            ok = o.write((const char *)b.data(), (std::streamsize)b.size()).good();
        }
        done[f.ref] = to.u8string();
        n += ok;
    }
    return n;
}

// ---- samples 5: the SAMPLES browser's library
namespace
{
bool name_less(const samples::Entry &a, const samples::Entry &b)
{
    std::string x = lower(a.name), y = lower(b.name);
    return x != y ? x < y : a.path < b.path;
}
// the audio files in dir itself (not its folders')
int audio_in(const fs::path &dir)
{
    std::error_code ec;
    int n = 0;
    for (auto it = fs::directory_iterator(dir, fs::directory_options::skip_permission_denied, ec);
         !ec && it != fs::directory_iterator(); it.increment(ec))
        if (it->is_regular_file(ec) && is_audio(it->path().u8string())) n++;
    return n;
}
std::string rel_name(const fs::path &p, const fs::path &root)
{
    std::error_code ec;
    fs::path r = fs::relative(p, root, ec);
    return ec || r.empty() ? p.filename().u8string() : r.generic_u8string();
}
}

std::string kit_of(const std::string &file, const std::string &folder)
{
    const fs::path dir = fs::u8path(file).parent_path();
    std::error_code ec;
    if (folder.empty() || fs::equivalent(dir, fs::u8path(folder), ec)) return "";
    fs::path r = fs::relative(dir, fs::u8path(folder), ec);
    const std::string s = ec || r.empty() ? dir.filename().u8string() : r.generic_u8string();
    return s.rfind("..", 0) == 0 ? dir.filename().u8string() : s;   // (outside the folder: its own name)
}

std::vector<samples::Entry> library(const std::string &folder)
{
    std::vector<samples::Entry> kits, files;
    std::error_code ec;
    const fs::path root = fs::u8path(folder);
    if (folder.empty() || !fs::is_directory(root, ec)) return {};
    for (auto it = fs::directory_iterator(root, fs::directory_options::skip_permission_denied, ec);
         !ec && it != fs::directory_iterator(); it.increment(ec))
        if (it->is_regular_file(ec) && is_audio(it->path().u8string()) && files.size() < MAX_LIST)
            files.push_back({it->path().u8string(), stem(it->path().u8string()), false, 0});
    for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, ec);
         !ec && it != fs::recursive_directory_iterator() && kits.size() < MAX_LIST; it.increment(ec))
    {
        if (it.depth() >= MAX_DEPTH - 1) it.disable_recursion_pending();
        if (!it->is_directory(ec)) continue;
        const std::string nm = it->path().filename().u8string();
        if (!nm.empty() && nm[0] == '.') { it.disable_recursion_pending(); continue; }   // (hidden folders: none)
        const int n = audio_in(it->path());
        if (n) kits.push_back({it->path().u8string(), rel_name(it->path(), root), true, n});
    }
    std::sort(kits.begin(), kits.end(), name_less);
    std::sort(files.begin(), files.end(), name_less);
    kits.insert(kits.end(), files.begin(), files.end());
    return kits;
}

std::vector<samples::Entry> kit_files(const std::string &dir)
{
    std::vector<samples::Entry> out;
    for (const std::string &f : expand({dir}))
        if (out.size() < MAX_LIST) out.push_back({f, stem(f), false, 0});
    return out;
}

std::vector<samples::Entry> find_files(const std::string &folder, const std::string &text, size_t max)
{
    std::vector<std::string> words;
    {
        std::string w;
        for (char c : lower(text) + " ")
            if (c == ' ') { if (!w.empty()) words.push_back(w), w.clear(); }
            else w += c;
    }
    std::vector<samples::Entry> out;
    std::error_code ec;
    const fs::path root = fs::u8path(folder);
    if (folder.empty() || words.empty() || !fs::is_directory(root, ec)) return out;
    size_t seen = 0;   // (at most so many files looked at, as find's)
    for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied, ec);
         !ec && it != fs::recursive_directory_iterator() && seen < 50000; it.increment(ec), seen++)
    {
        if (it->is_directory(ec))
        {
            const std::string nm = it->path().filename().u8string();
            if ((!nm.empty() && nm[0] == '.') || it.depth() >= MAX_DEPTH - 1) it.disable_recursion_pending();
            continue;
        }
        const std::string p = it->path().u8string();
        if (!is_audio(p)) continue;
        const std::string s = lower(stem(p));
        bool ok = true;
        for (const std::string &w : words) ok = ok && s.find(w) != std::string::npos;
        if (ok) out.push_back({p, stem(p), false, 0});
    }
    std::sort(out.begin(), out.end(), name_less);
    if (out.size() > max) out.resize(max);
    return out;
}
}
