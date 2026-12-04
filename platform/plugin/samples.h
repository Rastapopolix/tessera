/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
// User drum samples, the plugin's side (user samples, step 1b): a WAV or AIFF
// file decoded to 16-bit mono at the core's rate, shared by every instance that loads it (the same file at the same
// rate decoded once, kept while any pad holds it), and the name rules a kit dropped as a folder (or several files)
// goes to DRUM's 8 lanes by. No core here: the instance hands the data to tess_core_pad.
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace samples
{
using Data = std::shared_ptr<const std::vector<int16_t>>;

enum { LANES = 8, MAX_SECONDS = 30 };   // (DRUM's lanes, KICK .. BELL; a sample's longest, the rest cut)
const char *lane_name(int lane);        // KICK SNARE CLAP HAT C HAT O TOM RIM BELL

// a file this loads: .wav .wave .aif .aiff .aifc (any case)
bool is_audio(const std::string &path);
// a dropped path samples take: an audio file (is_audio) or a folder
bool droppable(const std::string &path);
// a file's name without its folder and its extension ("kick_01" from "/x/kick_01.wav")
std::string stem(const std::string &path);
// a WAV (PCM 8, 16, 24, 32 bit; float 32, 64; WAVE_FORMAT_EXTENSIBLE) or AIFF / AIFC (PCM 8..32 bit, sowt, fl32 / fl64)
// in memory, as 16-bit mono (its channels averaged) at rate Hz, at most MAX_SECONDS; false and err set when it is none
bool decode(const uint8_t *bytes, size_t n, uint32_t rate, std::vector<int16_t> &out, std::string &err);
// a file decoded (decode), from the shared cache when the same file (path, size, time) was loaded at rate before; null
// and err set when it could not be read
Data load(const std::string &path, uint32_t rate, std::string &err, uint32_t *size = nullptr, uint32_t *hash = nullptr);
// (load's size and hash: the file's bytes and their FNV-1a, to find it again; saved with the project's pads)
uint32_t hash_of(const uint8_t *b, size_t n);
// a file as a pad keeps it (tess_core_pad_ref_set, under TESS_PAD_REF bytes): its path relative to folder when it is
// in it ("DUBKIT/KICK.WAV", '/' between), else the whole path, else (too long) its name alone
std::string ref_of(const std::string &path, const std::string &folder, size_t room);
// a pad's file found again (ref_of's, its size; 0 any): the path itself, then under folder, then a file of that name
// and size anywhere in folder; "" none
std::string find(const std::string &ref, uint32_t size, const std::string &folder);
size_t cached();   // (tests) the decoded files kept now

// the pads' audio kept in the DAW's state (samples 2b, its TSMP part): each pad (track, lane) and its sample at the
// core's rate; a sample on several pads written once. pack: the part's body ("" when there is none or it would pass
// cap bytes); unpack: false when the bytes are not one
struct Embedded { int track = 0, lane = 0; uint32_t rate = 0; Data data; };
std::vector<uint8_t> pack_embedded(const std::vector<Embedded> &pads, size_t cap);
bool unpack_embedded(const uint8_t *b, size_t n, std::vector<Embedded> &pads);
enum : size_t { EMBED_MAX = 32u << 20 };   // (a project's embedded audio at most: 32 MB, else paths only)

// the lane a file's name says (kick|bd|kik KICK, snare|sd|snr SNARE, clap|cp CLAP,
// closed|chh|ch|hat HAT C, open|ohh|oh HAT O, tom|lt|mt|ht TOM, rim|rs|stick|side RIM, bell|cb|cow|perc|shaker BELL),
// -1 none
int lane_of(const std::string &path);
// paths as dropped: a folder its audio files (not its sub-folders'), a file itself when it is audio; sorted by name
std::vector<std::string> expand(const std::vector<std::string> &paths);
// a kit: for each lane, the index into files of the one it gets (by name, the first in name order; then the files no
// name placed fill the empty lanes in name order), -1 none
std::array<int, LANES> assign(const std::vector<std::string> &files);
}
