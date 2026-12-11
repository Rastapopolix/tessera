/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* User drum samples (samples.h), alone:
 *   - WAV: 16-bit stereo averaged to mono, 8-bit (unsigned), 24-bit, 32-bit float, WAVE_FORMAT_EXTENSIBLE; another
 *     rate resampled (48 kHz to 44.1 kHz: the length scaled, a sine's level kept); at most MAX_SECONDS;
 *   - AIFF (big-endian 16-bit), AIFC sowt (little-endian) and fl32; not audio, an unknown type: refused with a reason;
 *   - the cache: the same file at the same rate loaded once (the same data), another rate decoded again; forgotten
 *     when no pad holds it;
 *   - the name rules: kick_01 KICK, BD 808 KICK, open hat HAT O, closed hat / CH HAT C, sidestick RIM, cowbell BELL;
 *     a kit: named files to their lanes, the rest filling the empty lanes in name order; a folder its audio files.
 * usage: tessera-samples-test */
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "samples.h"

static int fails = 0;
#define CHECK(c, ...)                          \
    do                                         \
    {                                          \
        if (!(c))                              \
        {                                      \
            std::printf("FAIL: " __VA_ARGS__); \
            std::printf("\n");                 \
            fails++;                           \
        }                                      \
    } while (0)

namespace
{
void put(std::vector<uint8_t> &b, const char *s) { b.insert(b.end(), s, s + 4); }
void le(std::vector<uint8_t> &b, uint32_t v, int n) { for (int i = 0; i < n; i++) b.push_back((uint8_t)(v >> (8 * i))); }
void be(std::vector<uint8_t> &b, uint32_t v, int n) { for (int i = n - 1; i >= 0; i--) b.push_back((uint8_t)(v >> (8 * i))); }

// a WAV: fmt (type, channels, rate, bits), then the frames as given (bytes already laid out)
std::vector<uint8_t> wav(int type, int ch, uint32_t rate, int bits, const std::vector<uint8_t> &data, bool ext = false)
{
    std::vector<uint8_t> b;
    put(b, "RIFF"), le(b, 0, 4), put(b, "WAVE");
    put(b, "fmt "), le(b, ext ? 40 : 16, 4), le(b, ext ? 0xFFFE : (uint32_t)type, 2), le(b, (uint32_t)ch, 2), le(b, rate, 4);
    le(b, rate * (uint32_t)ch * (uint32_t)bits / 8, 4), le(b, (uint32_t)(ch * bits / 8), 2), le(b, (uint32_t)bits, 2);
    if (ext) le(b, 22, 2), le(b, (uint32_t)bits, 2), le(b, 0, 4), le(b, (uint32_t)type, 2), b.insert(b.end(), 14, 0);
    put(b, "LIST"), le(b, 3, 4), b.insert(b.end(), {1, 2, 3, 0});   // (another chunk, odd-sized: padded)
    put(b, "data"), le(b, (uint32_t)data.size(), 4), b.insert(b.end(), data.begin(), data.end());
    uint32_t n = (uint32_t)b.size() - 8;
    std::memcpy(&b[4], &n, 4);
    return b;
}
// an AIFF (aifc: AIFC with comp) of 16-bit (or fl32) frames, rate 44100
std::vector<uint8_t> aiff(int ch, uint32_t frames, int bits, const std::vector<uint8_t> &data, const char *comp = nullptr)
{
    std::vector<uint8_t> b;
    put(b, "FORM"), be(b, 0, 4), put(b, comp ? "AIFC" : "AIFF");
    put(b, "COMM"), be(b, comp ? 24 : 18, 4), be(b, (uint32_t)ch, 2), be(b, frames, 4), be(b, (uint32_t)bits, 2);
    const uint8_t r44100[10] = {0x40, 0x0E, 0xAC, 0x44, 0, 0, 0, 0, 0, 0};
    b.insert(b.end(), r44100, r44100 + 10);
    if (comp) put(b, comp), be(b, 0, 2);
    put(b, "SSND"), be(b, (uint32_t)data.size() + 8, 4), be(b, 0, 4), be(b, 0, 4);
    b.insert(b.end(), data.begin(), data.end());
    return b;
}
double rms(const std::vector<int16_t> &v)
{
    double s = 0;
    for (int16_t x : v) s += (double)x * x;
    return v.empty() ? 0 : std::sqrt(s / (double)v.size()) / 32768.0;
}
}

int main()
{
    using namespace samples;
    std::vector<int16_t> out;
    std::string err;
    {   // 16-bit stereo: L 0.5, R -0.25 averaged
        std::vector<uint8_t> d;
        for (int i = 0; i < 100; i++) le(d, (uint32_t)(uint16_t)16384, 2), le(d, (uint32_t)(uint16_t)-8192, 2);
        auto b = wav(1, 2, 44100, 16, d);
        CHECK(decode(b.data(), b.size(), 44100, out, err) && out.size() == 100 && std::abs(out[50] - 4096) <= 1,
              "16-bit stereo to mono (%zu, %d) %s", out.size(), out.empty() ? 0 : out[50], err.c_str());
    }
    {   // 8-bit unsigned, 24-bit, float, EXTENSIBLE
        auto b = wav(1, 1, 44100, 8, std::vector<uint8_t>(10, 192));
        CHECK(decode(b.data(), b.size(), 44100, out, err) && out.size() == 10 && std::abs(out[5] - 16384) <= 1, "8-bit (%d)", out.empty() ? 0 : out[5]);
        std::vector<uint8_t> d;
        for (int i = 0; i < 10; i++) le(d, 0xC00000, 3);   // (-0.5)
        b = wav(1, 1, 44100, 24, d);
        CHECK(decode(b.data(), b.size(), 44100, out, err) && out.size() == 10 && std::abs(out[5] + 16384) <= 1, "24-bit (%d)", out.empty() ? 0 : out[5]);
        d.clear();
        float f = 0.25f;
        uint32_t u;
        std::memcpy(&u, &f, 4);
        for (int i = 0; i < 10; i++) le(d, u, 4);
        b = wav(3, 1, 44100, 32, d);
        CHECK(decode(b.data(), b.size(), 44100, out, err) && out.size() == 10 && std::abs(out[5] - 8192) <= 1, "float (%d)", out.empty() ? 0 : out[5]);
        b = wav(3, 1, 44100, 32, d, true);
        CHECK(decode(b.data(), b.size(), 44100, out, err) && out.size() == 10 && std::abs(out[5] - 8192) <= 1, "EXTENSIBLE float");
    }
    {   // 48 kHz to 44.1 kHz: a 1 kHz sine, 0.5 s
        std::vector<uint8_t> d;
        for (int i = 0; i < 24000; i++) le(d, (uint32_t)(uint16_t)(int16_t)std::lround(16384 * std::sin(2 * 3.141592653589793 * 1000 * i / 48000.0)), 2);
        auto b = wav(1, 1, 48000, 16, d);
        CHECK(decode(b.data(), b.size(), 44100, out, err) && std::abs((long)out.size() - 22050) <= 2 &&
                  std::fabs(rms(out) - 0.5 / std::sqrt(2.0)) < 0.01,
              "48 kHz to 44.1 kHz (%zu frames, rms %.3f)", out.size(), rms(out));
        std::vector<uint8_t> big((size_t)44100 * 2 * (MAX_SECONDS + 5), 0);
        b = wav(1, 1, 44100, 16, big);
        CHECK(decode(b.data(), b.size(), 44100, out, err) && out.size() == (size_t)44100 * MAX_SECONDS, "cut to %d s (%zu)", MAX_SECONDS, out.size());
    }
    {   // AIFF, AIFC sowt, fl32
        std::vector<uint8_t> d;
        for (int i = 0; i < 10; i++) be(d, 16384, 2);
        auto b = aiff(1, 10, 16, d);
        CHECK(decode(b.data(), b.size(), 44100, out, err) && out.size() == 10 && out[3] == 16384, "AIFF 16-bit (%d) %s", out.empty() ? 0 : out[3], err.c_str());
        d.clear();
        for (int i = 0; i < 10; i++) le(d, (uint32_t)(uint16_t)-16384, 2);
        b = aiff(1, 10, 16, d, "sowt");
        CHECK(decode(b.data(), b.size(), 44100, out, err) && out.size() == 10 && out[3] == -16384, "AIFC sowt (%d)", out.empty() ? 0 : out[3]);
        d.clear();
        float f = -0.25f;
        uint32_t u;
        std::memcpy(&u, &f, 4);
        for (int i = 0; i < 10; i++) be(d, u, 4);
        b = aiff(1, 10, 32, d, "fl32");
        CHECK(decode(b.data(), b.size(), 44100, out, err) && out.size() == 10 && std::abs(out[3] + 8192) <= 1, "AIFC fl32 (%d)", out.empty() ? 0 : out[3]);
        b = aiff(1, 10, 16, d, "ima4");
        CHECK(!decode(b.data(), b.size(), 44100, out, err) && err.find("ima4") != std::string::npos, "AIFC ima4 refused (%s)", err.c_str());
    }
    {   // not audio; ADPCM WAV
        const char junk[] = "hello there, not a sound file";
        CHECK(!decode(reinterpret_cast<const uint8_t *>(junk), sizeof junk, 44100, out, err) && !err.empty(), "junk refused");
        auto b = wav(2, 1, 44100, 4, std::vector<uint8_t>(10, 0));
        CHECK(!decode(b.data(), b.size(), 44100, out, err) && err.find("TYPE 2") != std::string::npos, "ADPCM refused (%s)", err.c_str());
        b.resize(30);
        CHECK(!decode(b.data(), b.size(), 44100, out, err), "a cut-off WAV refused");
    }
    // the cache, the folder and the kit, on files
    namespace fs = std::filesystem;
    const fs::path dir = fs::temp_directory_path() / "tessera-samples-test";
    fs::remove_all(dir);
    fs::create_directories(dir / "sub");
    std::vector<uint8_t> d;
    for (int i = 0; i < 441; i++) le(d, (uint32_t)(uint16_t)(i * 10), 2);
    const auto b = wav(1, 1, 44100, 16, d);
    const char *names[] = {"BD 808.wav", "snare_02.WAV", "Open Hat.aif", "CH.wav", "zap.wav", "aaa.wav", "notes.txt",
                           "sub/Kick.wav"};
    for (const char *n : names)
    {
        std::ofstream f(dir / n, std::ios::binary);
        f.write(reinterpret_cast<const char *>(b.data()), (std::streamsize)b.size());
    }
    {
        Data a = load((dir / "BD 808.wav").u8string(), 44100, err), a2 = load((dir / "BD 808.wav").u8string(), 44100, err);
        CHECK(a && a == a2 && a->size() == 441 && cached() == 1, "loaded once, shared (%zu kept)", cached());
        Data c = load((dir / "BD 808.wav").u8string(), 48000, err);
        CHECK(c && c != a && std::abs((long)c->size() - 480) <= 1 && cached() == 2, "another rate: decoded again (%zu)", c ? c->size() : 0);
        Data bad = load((dir / "Open Hat.aif").u8string(), 44100, err);   // (a WAV named .aif: read by what it is)
        CHECK(bad && bad->size() == 441, "a file read by its bytes, not its name");
        Data none = load((dir / "missing.wav").u8string(), 44100, err);
        CHECK(!none && !err.empty(), "a missing file: none (%s)", err.c_str());
    }
    CHECK(cached() == 0, "forgotten when no pad holds it (%zu)", cached());
    CHECK(lane_of("kick_01.wav") == 0 && lane_of("/x/BD 808.wav") == 0 && lane_of("snare_02") == 1 && lane_of("CP.wav") == 2 &&
              lane_of("closed hat.wav") == 3 && lane_of("CH.wav") == 3 && lane_of("Open Hat.aif") == 4 && lane_of("OH-1") == 4 &&
              lane_of("tom low.wav") == 5 && lane_of("LT.wav") == 5 && lane_of("sidestick.wav") == 6 && lane_of("RS") == 6 &&
              lane_of("cowbell.wav") == 7 && lane_of("shaker.wav") == 7 && lane_of("zap.wav") == -1,
          "the name rules");
    std::vector<std::string> files = expand({(dir).u8string()});
    CHECK(files.size() == 6, "a folder: its audio files, not its sub-folder's or its .txt (%zu)", files.size());
    CHECK(!files.empty() && stem(files[0]) == "aaa", "sorted by name (%s)", files.empty() ? "" : stem(files[0]).c_str());
    auto k = assign(files);
    auto is = [&](int lane, const char *s) { return k[(size_t)lane] >= 0 && stem(files[(size_t)k[(size_t)lane]]) == s; };
    CHECK(is(0, "BD 808") && is(1, "snare_02") && is(3, "CH") && is(4, "Open Hat") && is(2, "aaa") && is(5, "zap") && k[6] < 0 && k[7] < 0,
          "a kit: named to their lanes, the rest (aaa, zap) to CLAP and TOM in name order");
    {   // samples 6: a kit's layers: every file a lane's name says goes to it, in name order (at most 4); the rest fill
        // the empty lanes one each
        std::vector<std::string> kl = {"a/kick_1.wav", "a/kick_2.wav", "a/kick_3.wav", "a/kick_4.wav", "a/kick_5.wav",
                                       "a/snare.wav", "a/zap.wav", "a/zip.wav"};
        auto L = assign_layers(kl);
        CHECK(L[0].size() == 4 && L[0][0] == 0 && L[0][3] == 3, "layers: kick_1..4 on KICK in order, kick_5 left out (%zu)", L[0].size());
        CHECK(L[1].size() == 1 && L[1][0] == 5, "layers: one snare, one layer");
        CHECK(L[2].size() == 1 && L[2][0] == 6 && L[3].size() == 1 && L[3][0] == 7 && L[4].empty(),
              "layers: zap, zip fill CLAP and HAT C, one each");
    }
    files = expand({(dir / "sub/Kick.wav").u8string(), (dir / "notes.txt").u8string(), (dir / "sub/Kick.wav").u8string()});
    CHECK(files.size() == 1, "files: the audio ones, once (%zu)", files.size());
    {   // samples 2a: a pad's file as kept (ref_of) and found again (find); load's size and hash
        const std::string kick = (dir / "sub/Kick.wav").u8string(), folder = dir.u8string();
        CHECK(ref_of(kick, folder, 112) == "sub/Kick.wav", "ref_of: in the folder, relative (%s)", ref_of(kick, folder, 112).c_str());
        CHECK(ref_of(kick, (dir / "elsewhere").u8string(), 200) == kick, "ref_of: outside it, whole");
        CHECK(ref_of(kick, "", 9) == "Kick.wav", "ref_of: too long, the name (%s)", ref_of(kick, "", 9).c_str());
        uint32_t sz = 0, h = 0;
        Data k = load(kick, 44100, err, &sz, &h);
        CHECK(k && sz == b.size() && h == hash_of(b.data(), b.size()), "load: the file's size and hash (%u)", sz);
        uint32_t sz2 = 0, h2 = 0;
        Data k2 = load(kick, 44100, err, &sz2, &h2);
        CHECK(k2 == k && sz2 == sz && h2 == h, "load from the cache: the same size and hash");
        auto same = [&](const std::string &a) {   // (the same file: on Windows the separators may differ)
            std::error_code e;
            return !a.empty() && fs::equivalent(fs::u8path(a), fs::u8path(kick), e);
        };
        CHECK(same(find("sub/Kick.wav", sz, folder)), "find: under the folder");
        CHECK(same(find(kick, sz, "")), "find: a whole path");
        CHECK(same(find("OLDKIT/kick.WAV", sz, folder)), "find: by name and size anywhere in the folder");
        CHECK(find("OLDKIT/kick.WAV", sz + 1, folder).empty(), "find: the size differs: none");
        CHECK(find("nothing.wav", 0, folder).empty(), "find: none");
    }
    {   // samples 2b: the pads' audio in the DAW's state (TSMP): packed and back, a sample on two pads once, the cap
        auto a = std::make_shared<std::vector<int16_t>>(std::vector<int16_t>{1, -2, 300, -32768, 32767});
        auto c = std::make_shared<std::vector<int16_t>>(std::vector<int16_t>{7, 8});
        std::vector<Embedded> in = {{3, 0, 44100, a}, {3, 4, 44100, c}, {5, 0, 44100, a}};
        std::vector<uint8_t> blob = pack_embedded(in, EMBED_MAX);
        CHECK(blob.size() == 1 + 2 + (8 + 10) + (8 + 4) + 1 + 3 * 4, "TSMP: a sample on two pads written once (%zu B)", blob.size());
        std::vector<Embedded> out;
        CHECK(unpack_embedded(blob.data(), blob.size(), out) && out.size() == 3 && out[0].track == 3 && out[1].lane == 4 &&
                  out[2].track == 5 && out[0].rate == 44100 && *out[0].data == *a && *out[1].data == *c && out[0].data == out[2].data,
              "TSMP: back as packed, the shared sample shared");
        CHECK(pack_embedded(in, 20).empty(), "TSMP: past the cap, none");
        {   // samples 6: a layer's audio kept with its layer (the lane byte's high bits)
            std::vector<Embedded> li = {{2, 7, 44100, a, 3}, {2, 7, 44100, c, 0}}, lo;
            std::vector<uint8_t> lb = pack_embedded(li, EMBED_MAX);
            CHECK(unpack_embedded(lb.data(), lb.size(), lo) && lo.size() == 2 && lo[0].lane == 7 && lo[0].layer == 3 &&
                      lo[1].layer == 0 && *lo[0].data == *a,
                  "TSMP: layers back with their lane");
        }
        CHECK(pack_embedded({}, EMBED_MAX).empty(), "TSMP: no pads, none");
        blob.pop_back();
        CHECK(!unpack_embedded(blob.data(), blob.size(), out) && out.empty(), "TSMP: cut short, refused");
    }
    {   // samples 2d: SAVE's kit folder next to the .tsp
        CHECK(fs::u8path(kit_dir("/a/b/MYSONG.tsp")) == fs::u8path("/a/b/MYSONG.samples"), "kit_dir: MYSONG.samples");
        std::vector<int16_t> pcm = {0, 1000, -1000, 32767, -32768};
        std::vector<uint8_t> w = wav_bytes(pcm.data(), pcm.size(), 48000);
        std::vector<int16_t> back;
        std::string err;
        bool near = w.size() == 44 + 10 && decode(w.data(), w.size(), 48000, back, err) && back.size() == pcm.size();
        for (size_t k = 0; near && k < pcm.size(); k++) near = std::abs(back[k] - pcm[k]) <= 1;
        CHECK(near, "wav_bytes: decodes back the same (%zu B) %s", w.size(), err.c_str());
        const fs::path lib = dir / "lib", other = dir / "elsewhere", kit = dir / "SONG.samples";
        fs::create_directories(lib / "DUB"), fs::create_directories(other);
        auto put = [](const fs::path &p, size_t n) {
            std::ofstream o(p, std::ios::binary);
            std::vector<uint8_t> b = wav(1, 1, 44100, 16, std::vector<uint8_t>(n * 2, 7));
            o.write((const char *)b.data(), (std::streamsize)b.size());
            return (uint32_t)b.size();
        };
        uint32_t s1 = put(lib / "DUB" / "KICK.WAV", 10), s2 = put(other / "KICK.WAV", 20), s3 = put(other / "SNARE.WAV", 30);
        auto d = std::make_shared<const std::vector<int16_t>>(pcm);
        std::vector<KitFile> files = {
            {"DUB/KICK.WAV", s1, d, 48000},
            {(other / "KICK.WAV").u8string(), s2, d, 48000},     // (a whole path, the same name: 2/)
            {(other / "SNARE.WAV").u8string(), s3, d, 48000},
            {"DUB/KICK.WAV", s1, d, 48000},                      // (the same file again: once)
            {"GONE/CLAP.WAV", 999, d, 48000},                    // (not found: written from the data)
            {"../../ESCAPE.WAV", 0, d, 48000},                   // (would leave the folder: its name alone)
        };
        int n = save_kit(files, kit.u8string(), lib.u8string(), err);
        CHECK(n == 5, "save_kit: 5 files (%d) %s", n, err.c_str());
        CHECK(fs::file_size(kit / "DUB" / "KICK.WAV") == s1 && fs::file_size(kit / "KICK.WAV") == s2 &&
                  fs::file_size(kit / "SNARE.WAV") == s3,
              "save_kit: a relative ref at its path, a whole path's by name");
        CHECK(fs::exists(kit / "GONE" / "CLAP.WAV") && fs::file_size(kit / "GONE" / "CLAP.WAV") == w.size(),
              "save_kit: a missing file written from its data");
        CHECK(fs::exists(kit / "ESCAPE.WAV") && !fs::exists(dir.parent_path() / "ESCAPE.WAV"), "save_kit: .. kept inside");
        std::vector<KitFile> clash = {{(lib / "DUB" / "KICK.WAV").u8string(), s1, d, 48000}, {(other / "KICK.WAV").u8string(), s2, d, 48000}};
        fs::remove_all(kit);
        CHECK(save_kit(clash, kit.u8string(), "", err) == 2 && fs::file_size(kit / "KICK.WAV") == s1 &&
                  fs::file_size(kit / "2" / "KICK.WAV") == s2,
              "save_kit: a second file of one name in 2/");
        CHECK(fs::equivalent(fs::u8path(find("/nowhere/KICK.WAV", s2, kit.u8string())), kit / "2" / "KICK.WAV"),
              "find in the kit folder: by name and size");
    }
    {   // samples 5: the SAMPLES browser's library: kits (folders with audio, at any depth, hidden ones left out), loose
        // files after them, each in name order; a kit's files; FIND by words anywhere
        const fs::path lib = dir / "browse";
        fs::remove_all(lib);
        auto touch = [](const fs::path &p) { fs::create_directories(p.parent_path()); std::ofstream(p) << "x"; };
        touch(lib / "zeta.wav"), touch(lib / "Alpha.aif"), touch(lib / "readme.txt");
        touch(lib / "DUB" / "KICK.WAV"), touch(lib / "DUB" / "snare 2.wav"), touch(lib / "DUB" / "info.txt");
        touch(lib / "808" / "BD.wav");
        touch(lib / "Packs" / "House" / "kick.wav");   // (Packs holds no audio itself: only "Packs/House" shows)
        touch(lib / ".hidden" / "kick.wav");
        std::vector<Entry> l = library(lib.u8string());
        CHECK(l.size() == 5, "library: 3 kits + 2 files (%d)", (int)l.size());
        if (l.size() == 5)
        {
            CHECK(l[0].kit && l[0].name == "808" && l[0].files == 1, "library: 808 first (%s)", l[0].name.c_str());
            CHECK(l[1].kit && l[1].name == "DUB" && l[1].files == 2, "library: DUB, 2 files (%d)", l[1].files);
            CHECK(l[2].kit && l[2].name == "Packs/House", "library: a kit in a folder of folders (%s)", l[2].name.c_str());
            CHECK(!l[3].kit && l[3].name == "Alpha" && !l[4].kit && l[4].name == "zeta", "library: files after, any case");
        }
        std::vector<Entry> k = kit_files((lib / "DUB").u8string());
        CHECK(k.size() == 2 && k[0].name == "KICK" && k[1].name == "snare 2", "kit_files: its audio, by name");
        std::vector<Entry> f = find_files(lib.u8string(), "KICK");
        CHECK(f.size() == 2, "find: KICK in DUB and Packs/House, not .hidden (%d)", (int)f.size());
        CHECK(find_files(lib.u8string(), "snare 2").size() == 1 && find_files(lib.u8string(), "sn 2").size() == 1,
              "find: every word");
        CHECK(find_files(lib.u8string(), "").empty() && find_files(lib.u8string(), "tom").empty(), "find: nothing");
        CHECK(kit_of((lib / "Packs" / "House" / "kick.wav").u8string(), lib.u8string()) == "Packs/House" &&
                  kit_of((lib / "zeta.wav").u8string(), lib.u8string()).empty(),
              "kit_of: the folder under the library, none at its top");
        CHECK(library((dir / "nowhere").u8string()).empty() && library("").empty(), "library: no folder, none");
    }
    fs::remove_all(dir);
    std::printf(fails ? "samples test: %d FAILED\n" : "samples test: ok\n", fails);
    return fails ? 1 : 0;
}
