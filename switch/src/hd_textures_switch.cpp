// Mods on Switch. Foxhollow's desktop mod loader (native mod DLLs) cannot run here, so this file provides
// its fhModsInit / fhModsShutdown entry points and does the two data-only parts:
//
// HD textures: registers replacement textures with Aurora, which swaps them in when the game uploads a
// texture with a matching hash. Folders, in priority order (later folders win when two contain the same
// texture):
//   sdmc:/switch/SFA-NX/mods/hd/             the community pack (GameBanana's GSA folder contents)
//   sdmc:/switch/SFA-NX/mods/<name>/textures  any other packs, in alphabetical order
//
// Disc file overlays: every file under sdmc:/switch/SFA-NX/mods/<name>/overlay/ replaces the disc file
// with the same path (overlay/foo/bar.bin -> /foo/bar.bin), or adds it when the disc has none. Same
// layout as Foxhollow's desktop loader, but no mod.json is needed. When two mods carry the same path, the
// later one in alphabetical order wins. Overlays apply even when HD textures are turned off.
#include <dolphin/gx/GXStruct.h>
#include <aurora/dvd.h>
#include <aurora/texture.hpp>

#include <switch.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <utility>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

extern "C" void pc_log_line(const char* fmt, ...);
extern "C" int sfaSwitchMenuIniValue(const char* key, int def);
// Code mods built into the NRO (mod_host_switch.cpp).
extern "C" void sfaCodeModsInit(const char* modsRoot);
extern "C" void sfaCodeModsShutdown(void);
// Whether a mods/<folder> is turned on (the - menu's Mods tab, config.json / mod.json "enabled").
extern "C" int sfaModFolderEnabled(const char* dir);

namespace {

namespace fs = std::filesystem;

// Registered folders (kept so they can be unregistered at shutdown) and the skip count of the folder being
// loaded.
std::vector<aurora::texture::ReplacementGroup> g_groups;
unsigned g_skipped;

// Texture hashes in the GameBanana pack that Foxhollow's own curated copy of the pack leaves out (fur,
// sky and one Dinosaur Planet texture; 34 files). They are skipped so the Switch version looks like the
// desktop one.
constexpr const char* kSkipped[] = {
    "1695e148ba2cc6f9", "9eacd6ca017679da", "d0e43143c96ed693", "878290f3c6945402", "03691e7df483a532",
    "08a71716e956c396", "1e38dadbceb381f9", "24720a1c21cce6ba", "2d44c1d0adbfc21f", "3bfada4130b49a77",
    "4cd2e3d25cfec504", "50631bbc0627cbf5", "57330f3ea9e3d092", "5a1275c32f48b12b", "5b39a8136bd9bb6c",
    "60de20bca4265a6a", "6336d7aca44965bf", "7414cf0651403711", "7cda5483bf42a85e", "8a69f0d59a4fbedf",
    "93334a30167e06a1", "95cc865706adaa2d", "a6816835cbfb4188", "a8037c56bad7c516", "a8ee0549afd2c8df",
    "af732d5c3bb4ea7b", "b44d49c3ebbbbe63", "b88b70b2d292a4f8", "bb0ae4d0bc1cd5fe", "bd4b75f88808b3f0",
    "c2654573c7af59a0", "cbfa514664e04fa5", "f3a925346e69b5d7", "fc6681e95c5eb5ef",
};

// Aurora's per-file filter: rejects any file whose name contains one of the skipped hashes (any case).
bool accept(std::string_view name) {
    std::string lower(name);
    for (char& c : lower) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    for (const char* hash : kSkipped) {
        if (lower.find(hash) != std::string::npos) {
            ++g_skipped;
            return false;
        }
    }
    return true;
}

// One overlaid disc file: its disc path ("/foo/bar.bin") and the SD file that replaces it. Kept alive
// until shutdown because Aurora holds pointers to discPath and to the entry (as userData).
struct OverlayEntry {
    std::string discPath;
    std::string filePath;
};
std::vector<std::unique_ptr<OverlayEntry>> g_overlayEntries;
std::vector<AuroraOverlayFile> g_overlayFiles;

// Aurora overlay callbacks: plain stdio on the SD file. Each open gets its own FILE*, so reads from
// different threads never share a handle.
void* overlay_open(void* userData) {
    const auto* entry = static_cast<const OverlayEntry*>(userData);
    return entry != nullptr ? std::fopen(entry->filePath.c_str(), "rb") : nullptr;
}
void overlay_close(void* handle) {
    if (handle != nullptr) {
        std::fclose(static_cast<std::FILE*>(handle));
    }
}
int64_t overlay_read(void* handle, uint8_t* buf, size_t len) {
    return handle != nullptr ? static_cast<int64_t>(std::fread(buf, 1, len, static_cast<std::FILE*>(handle))) : -1;
}
int64_t overlay_seek(void* handle, int64_t offset, int32_t whence) {
    auto* file = static_cast<std::FILE*>(handle);
    if (file == nullptr || fseeko(file, static_cast<off_t>(offset), whence) != 0) {
        return -1;
    }
    return static_cast<int64_t>(ftello(file));
}

// Collects every mods/<name>/overlay/ file (mods in alphabetical order, so a later mod replaces an earlier
// one's file with the same path) and hands the list to Aurora, which rebuilds the disc's file table.
// Logs one line per file so a bug report shows what was replaced.
void register_overlays(const fs::path& modsRoot) {
    std::error_code ec;
    std::vector<fs::path> roots;
    for (fs::directory_iterator it(modsRoot, ec), end; !ec && it != end; it.increment(ec)) {
        const fs::path overlay = it->path() / "overlay";
        // Own error code: is_directory sets it for a missing path (libstdc++), and sharing the iterator's
        // ec ended this loop after the first folder without overlay/ (mods/hd), hiding every later mod.
        std::error_code dirEc;
        const bool hasOverlay = fs::is_directory(overlay, dirEc);
        // A turned-off mod (Mods tab) keeps the disc's files: Fox stays Fox without Krystal's models.
        const bool enabled = sfaModFolderEnabled(it->path().string().c_str()) != 0;
        // One line per mods/ entry, so a log shows where a mod's files ended up when nothing is overlaid.
        pc_log_line("[sfa-nx] mods: found %s (%s%s)", it->path().string().c_str(),
                    hasOverlay ? "has overlay/" : "no overlay/", enabled ? "" : ", turned off");
        if (hasOverlay && enabled) {
            roots.push_back(overlay);
        }
    }
    if (ec) {
        pc_log_line("[sfa-nx] mods: cannot list %s: %s", modsRoot.string().c_str(), ec.message().c_str());
    }
    ec.clear();
    std::sort(roots.begin(), roots.end());
    // Disc path (lower case, as the disc's file table is case-insensitive) -> index in g_overlayEntries.
    std::vector<std::pair<std::string, size_t>> byPath;
    for (const fs::path& root : roots) {
        for (fs::recursive_directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
            if (!it->is_regular_file(ec)) {
                continue;
            }
            auto entry = std::make_unique<OverlayEntry>();
            // lexically_relative, not fs::relative: the latter canonicalises through the filesystem first,
            // which fails on sdmc: paths and left every disc path empty (so nothing was overlaid).
            entry->discPath = "/" + it->path().lexically_relative(root).generic_string();
            entry->filePath = it->path().string();
            const std::uintmax_t size = it->file_size(ec);
            if (ec || entry->discPath == "/" || entry->discPath.rfind("/..", 0) == 0) {
                pc_log_line("[sfa-nx] mods: skipped %s (%s)", entry->filePath.c_str(),
                            ec ? ec.message().c_str() : "no disc path");
                ec.clear();
                continue;
            }
            std::string key = entry->discPath;
            for (char& c : key) {
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            pc_log_line("[sfa-nx] mods: overlay %s (%ju bytes) from %s", entry->discPath.c_str(), size,
                        entry->filePath.c_str());
            AuroraOverlayFile file{};
            file.size = static_cast<size_t>(size);
            auto same = std::find_if(byPath.begin(), byPath.end(), [&](const auto& p) { return p.first == key; });
            if (same != byPath.end()) {
                // A later mod wins: replace the earlier entry in place.
                g_overlayEntries[same->second] = std::move(entry);
                g_overlayFiles[same->second] = file;
                continue;
            }
            byPath.emplace_back(key, g_overlayEntries.size());
            g_overlayEntries.push_back(std::move(entry));
            g_overlayFiles.push_back(file);
        }
        ec.clear();
    }
    if (g_overlayEntries.empty()) {
        return;
    }
    // Point each Aurora entry at its (now final) OverlayEntry; the strings no longer move.
    for (size_t i = 0; i < g_overlayEntries.size(); ++i) {
        g_overlayFiles[i].fileName = g_overlayEntries[i]->discPath.c_str();
        g_overlayFiles[i].userData = g_overlayEntries[i].get();
    }
    static const AuroraOverlayCallbacks callbacks{
        .open = overlay_open,
        .close = overlay_close,
        .read = overlay_read,
        .seek = overlay_seek,
    };
    aurora_dvd_overlay_callbacks(&callbacks);
    std::vector<s32> entryNums(g_overlayFiles.size(), -1);
    aurora_dvd_overlay_files(g_overlayFiles.data(), g_overlayFiles.size(), entryNums.data());
    size_t accepted = 0;
    for (s32 n : entryNums) {
        accepted += n >= 0 ? 1 : 0;
    }
    pc_log_line("[sfa-nx] mods: %zu overlay files registered (%zu accepted)", g_overlayFiles.size(), accepted);
}

} // namespace

// Called once at startup by Foxhollow, after the disc is open. Registers disc file overlays first (always),
// then starts the built-in code mods whose folders are present, then the HD textures, which it skips when they are turned off in the - menu (switch_menu.ini
// hd_textures 0; the setting applies at the next start). Logs the count and load time of each folder.
extern "C" void fhModsInit(int, char**, const char* userPath) {
    register_overlays(fs::path("sdmc:/switch/SFA-NX") / "mods");
    sfaCodeModsInit("sdmc:/switch/SFA-NX/mods");
    if (userPath == nullptr || sfaSwitchMenuIniValue("hd_textures", 1) == 0) {
        pc_log_line("[sfa-nx] HD textures off");
        return;
    }
    const fs::path app = "sdmc:/switch/SFA-NX";
    std::error_code ec;
    std::vector<fs::path> dirs;
    if (fs::is_directory(app / "mods" / "hd", ec)) {
        dirs.push_back(app / "mods" / "hd");
    }
    std::vector<fs::path> mods;
    for (fs::directory_iterator it(app / "mods", ec), end; !ec && it != end; it.increment(ec)) {
        const fs::path textures = it->path() / "textures";
        // Own error code: is_directory sets it for a missing path, which would end this loop early.
        std::error_code dirEc;
        if (fs::is_directory(textures, dirEc) && sfaModFolderEnabled(it->path().string().c_str()) != 0) {
            mods.push_back(textures);  // skipped while the mod is turned off in the Mods tab
        }
    }
    std::sort(mods.begin(), mods.end());
    dirs.insert(dirs.end(), mods.begin(), mods.end());
    if (dirs.empty()) {
        pc_log_line("[sfa-nx] HD textures: none in %s/mods/hd", app.string().c_str());
        return;
    }
    for (size_t i = 0; i < dirs.size(); ++i) {
        const u64 t0 = armTicksToNs(armGetSystemTick());
        aurora::texture::ReplacementOptions options{};
        // Higher priority wins, so mods/hd (i = 0) is overridden by the extra packs.
        options.priority = static_cast<int32_t>(i + 1);
        options.accept = accept;
        g_skipped = 0;
        auto group = aurora::texture::load_replacement_directory(dirs[i], options);
        pc_log_line("[sfa-nx] HD textures: %zu from %s (%u skipped) in %.0f ms", group.registrations.size(),
                    dirs[i].string().c_str(), g_skipped,
                    static_cast<double>(armTicksToNs(armGetSystemTick()) - t0) / 1e6);
        if (!group.registrations.empty()) {
            g_groups.push_back(std::move(group));
        }
    }
}

// At exit: stops the code mods (undoing their hooks), then removes all registered texture replacements.
extern "C" void fhModsShutdown(void) {
    sfaCodeModsShutdown();
    for (const auto& group : g_groups) {
        aurora::texture::unregister_replacements(group);
    }
    g_groups.clear();
}
