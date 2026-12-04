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
        CHECK(pack_embedded({}, EMBED_MAX).empty(), "TSMP: no pads, none");
        blob.pop_back();
        CHECK(!unpack_embedded(blob.data(), blob.size(), out) && out.empty(), "TSMP: cut short, refused");
    }
    fs::remove_all(dir);
    std::printf(fails ? "samples test: %d FAILED\n" : "samples test: ok\n", fails);
    return fails ? 1 : 0;
}
