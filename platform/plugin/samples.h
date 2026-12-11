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
struct Embedded { int track = 0, lane = 0; uint32_t rate = 0; Data data; int layer = 0; };   // (layer: samples 6,
// 0..3, kept in the pad's lane byte's high bits: an older Cosmati refuses a TSMP with layers and finds the files)
std::vector<uint8_t> pack_embedded(const std::vector<Embedded> &pads, size_t cap);
bool unpack_embedded(const uint8_t *b, size_t n, std::vector<Embedded> &pads);
enum : size_t { EMBED_MAX = 32u << 20 };   // (a project's embedded audio at most: 32 MB, else paths only)

// samples 2d: SAVE's kit folder. A .tsp's samples go in a folder next to it ("MYSONG.samples" for "MYSONG.tsp"), so
// the pair can be copied or zipped whole; OPEN looks there for a pad's file after the sample folder
std::string kit_dir(const std::string &tsp_path);
// a 16-bit mono WAV file's bytes (a pad's data written out when its file is no longer found)
std::vector<uint8_t> wav_bytes(const int16_t *s, size_t n, uint32_t rate);
struct KitFile
{
    std::string ref;     // the pad's ref (ref_of)
    uint32_t size = 0;   // its file's size (0 unknown)
    Data data;           // its sample as played (written as a WAV when the file is not found)
    uint32_t rate = 0;
};
// the pads' files copied into dir (made if need be): each ref once, at its relative path (a whole path's: its name;
// a second file of the same name: in "2/", "3/" ..), found as find(ref, size, folder) does, else data written as a
// WAV of that name; the files put there, -1 (err set) when the folder could not be made
int save_kit(const std::vector<KitFile> &files, const std::string &dir, const std::string &folder, std::string &err);

// the lane a file's name says (kick|bd|kik KICK, snare|sd|snr SNARE, clap|cp CLAP,
// closed|chh|ch|hat HAT C, open|ohh|oh HAT O, tom|lt|mt|ht TOM, rim|rs|stick|side RIM, bell|cb|cow|perc|shaker BELL),
// -1 none
int lane_of(const std::string &path);
// paths as dropped: a folder its audio files (not its sub-folders'), a file itself when it is audio; sorted by name
std::vector<std::string> expand(const std::vector<std::string> &paths);
// a kit: for each lane, the index into files of the one it gets (by name, the first in name order; then the files no
// name placed fill the empty lanes in name order), -1 none
std::array<int, LANES> assign(const std::vector<std::string> &files);
// samples 6: a kit with layers: for each lane the files it gets, in order (its layers: up to LAYERS, the first the
// softest): every file whose name says that lane, in name order; then the files no name placed fill the empty lanes in
// name order, one each (as assign). A lane's files past LAYERS are left out
enum { LAYERS = 4 };
std::array<std::vector<int>, LANES> assign_layers(const std::vector<std::string> &files);

// samples 5, the SAMPLES browser: the sample folder's library. Its kits (its folders, each holding audio files, at any
// depth; a folder of folders shows the ones inside, "DUB/KIT A") and its loose audio files, kits first, each in name
// order (any case); at most MAX_LIST of each. A kit's name is its path under the folder, '/' between
struct Entry
{
    std::string path;   // the folder or the file, whole
    std::string name;   // what the list shows: a kit's path under the folder, a file's name without its extension
    bool kit = false;
    int files = 0;      // a kit's audio files (its own, not its folders')
};
enum { MAX_LIST = 500, MAX_DEPTH = 4 };
std::vector<Entry> library(const std::string &folder);
// a kit's files (expand's: its own audio files, sorted by name), as Entries
std::vector<Entry> kit_files(const std::string &dir);
// FIND: the audio files anywhere in folder whose name (stem) holds every word of text (any case; words split at
// spaces), name order, at most max; each file's name is its stem, and its kit (the folder it is in, under folder) is
// kept in Entry::path's parent
std::vector<Entry> find_files(const std::string &folder, const std::string &text, size_t max = 200);
// the kit a file is in, as the list says it (its folder's path under folder, '/' between), "" at the folder's top
std::string kit_of(const std::string &file, const std::string &folder);
}
