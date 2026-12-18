// Manhunt HD Pack.exe: ports a Manhunt PC texture pack (RenderWare .txd files, such as the "Manhunt HD Remaster") to
// this Xbox port, into textures\replacement beside the exe.
//
//   Manhunt HD Pack.exe [the pack's or the installed PC game's folder]
//
// With no folder it opens a folder picker; dropping a folder on the exe works too. The game is read from the assets
// folder beside the exe: the disc image (.iso) or the extracted files. For every texture of the Xbox game's .txd
// files it finds the PC texture of the same name in the matching PC .txd (levels\asylum\pak\modelsXBOX.txd and
// modelspc.txd, pictures\menu\MAIN_EX.TXD and main_ep.txd, ...), and writes it as a DDS file named with the Xbox
// texture's key: a hash of its level 0 bytes, size and format (gpu/texturedumper.cpp and gpu::Hash in the SDK). The
// port draws that image in its place. Nothing of the game or of a pack is in this program.
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {

// gpu::Hash of the SDK (runtime/gpu/shaders.cpp), bit for bit
uint64_t Mix(uint64_t a, uint64_t b) {
    unsigned __int128 r = static_cast<unsigned __int128>(a) * b;
    return uint64_t(r) ^ uint64_t(r >> 64);
}

uint64_t Hash(const void* p, size_t n, uint64_t h = 1469598103934665603ull) {
    constexpr uint64_t k0 = 0x9E3779B97F4A7C15ull, k1 = 0xE7037ED1A0B428DBull;
    const uint8_t* b = static_cast<const uint8_t*>(p);
    uint64_t seed = h ^ k0;
    size_t i = 0;
    for (; i + 16 <= n; i += 16) {
        uint64_t x, y;
        std::memcpy(&x, b + i, 8);
        std::memcpy(&y, b + i + 8, 8);
        seed = Mix(x ^ k1, y ^ seed);
    }
    if (size_t r = n - i) {
        uint64_t x = 0, y = 0;
        if (r >= 8) {
            std::memcpy(&x, b + i, 8);
            std::memcpy(&y, b + n - 8, 8);
        } else {
            std::memcpy(&x, b + i, r);
        }
        seed = Mix(x ^ k1, y ^ seed ^ r);
    }
    return Mix(seed ^ k0, uint64_t(n) ^ k1);
}

using Bytes = std::vector<uint8_t>;

uint32_t U32(const Bytes& d, size_t o) { return o + 4 <= d.size() ? *reinterpret_cast<const uint32_t*>(&d[o]) : 0; }
uint16_t U16(const Bytes& d, size_t o) { return o + 2 <= d.size() ? *reinterpret_cast<const uint16_t*>(&d[o]) : 0; }

std::string Lower(std::string s) {
    for (char& c : s) c = char(std::tolower(uint8_t(c)));
    return s;
}

// RenderWare texture dictionaries

constexpr uint32_t kTxd = 0x16, kStruct = 0x01, kNative = 0x15;
constexpr uint32_t kPlatformXbox = 5, kPlatformD3D9 = 9;
constexpr uint32_t kPal8 = 0x2000, kPal4 = 0x4000;

struct Texture {
    std::string name;
    uint32_t width = 0, height = 0, raster = 0, dxt = 0;
    Bytes palette;
    Bytes level0;                // Xbox: as stored
    std::vector<Bytes> levels;   // PC: every mipmap
};

size_t DxtSize(uint32_t w, uint32_t h, uint32_t block) {
    return size_t(std::max(1u, (w + 3) / 4)) * std::max(1u, (h + 3) / 4) * block;
}

template <class F>
void Chunks(const Bytes& d, size_t start, size_t end, F f) {
    for (size_t o = start; o + 12 <= end;) {
        uint32_t type = U32(d, o), size = U32(d, o + 4);
        size_t s = o + 12, e = std::min(end, s + size);
        f(type, s, e);
        o = s + size;
        if (size == 0 && type == 0) break;
    }
}

std::string Name(const Bytes& d, size_t o) {
    std::string s;
    for (size_t i = 0; i < 32 && o + i < d.size() && d[o + i]; i++) s += char(d[o + i]);
    return s;
}

bool Native(const Bytes& d, size_t o, size_t end, Texture& t) {
    uint32_t platform = U32(d, o);
    t.name = Name(d, o + 8);
    t.raster = U32(d, o + 72);
    if (platform == kPlatformXbox) {
        t.width = U16(d, o + 80);
        t.height = U16(d, o + 82);
        t.dxt = d[o + 87];
        uint32_t total = U32(d, o + 88);
        size_t p = o + 92;
        size_t pal = (t.raster & kPal8) ? 1024 : (t.raster & kPal4) ? 128 : 0;
        if (pal) t.palette.assign(d.begin() + p, d.begin() + std::min(d.size(), p + pal));
        p += pal;
        size_t n;
        if (t.dxt) {
            n = DxtSize(t.width, t.height, t.dxt == 0xC ? 8 : 16);
        } else {
            uint32_t f = t.raster & 0xF00;
            uint32_t bpp = (t.raster & kPal8) ? 8 : (t.raster & kPal4) ? 4 : (f == 0x500 || f == 0x600) ? 32 : f == 0x400 ? 8 : 16;
            n = size_t(t.width) * t.height * bpp / 8;
        }
        n = std::min<size_t>(n, total);
        if (p + n > end) return false;
        t.level0.assign(d.begin() + p, d.begin() + p + n);
        return true;
    }
    // PC, D3D8: the DXT number in the last header byte; D3D9: a FourCC before the size
    uint32_t fourcc = U32(d, o + 76);
    t.width = U16(d, o + 80);
    t.height = U16(d, o + 82);
    uint32_t count = d[o + 85];
    t.dxt = d[o + 87];
    if (platform == kPlatformD3D9) t.dxt = (fourcc & 0x00FFFFFF) == 0x545844 ? (fourcc >> 24) - '0' : 0;
    size_t p = o + 88;
    if (t.raster & kPal8) p += 1024;
    else if (t.raster & kPal4) p += 64;
    for (uint32_t i = 0; i < count && p + 4 <= end; i++) {
        uint32_t n = U32(d, p);
        p += 4;
        if (p + n > end) break;
        t.levels.emplace_back(d.begin() + p, d.begin() + p + n);
        p += n;
    }
    return !t.levels.empty();
}

std::vector<Texture> ReadTxd(const Bytes& d) {
    std::vector<Texture> out;
    Chunks(d, 0, d.size(), [&](uint32_t type, size_t s, size_t e) {
        if (type != kTxd) return;
        Chunks(d, s, e, [&](uint32_t t2, size_t s2, size_t e2) {
            if (t2 != kNative) return;
            bool done = false;
            Chunks(d, s2, e2, [&](uint32_t t3, size_t s3, size_t e3) {
                if (done || t3 != kStruct) return;
                done = true;
                Texture t;
                if (Native(d, s3, e3, t)) out.push_back(std::move(t));
            });
        });
    });
    return out;
}

// the Xbox texture format (NV2A / Xbox D3DFORMAT, swizzled) the port keys a texture by
int XboxFormat(const Texture& t) {
    switch (t.dxt) {
        case 0xC: return 0x0C;
        case 0xE: return 0x0E;
        case 0xF: return 0x0F;
        case 0: break;
        default: return -1;
    }
    if (t.raster & kPal8) return 0x0B;
    switch (t.raster & 0xF00) {
        case 0x100: return 0x02;
        case 0x200: return 0x05;
        case 0x300: return 0x04;
        case 0x400: return 0x00;
        case 0x500: return 0x06;
        case 0x600: return 0x07;
        case 0xA00: return 0x03;
    }
    return -1;
}

uint64_t Key(const Texture& t, uint32_t format) {
    uint32_t shape[] = {format, t.width, t.height};
    uint64_t k = Hash(t.level0.data(), t.level0.size(), Hash(shape, sizeof(shape)));
    if (!t.palette.empty()) {
        Bytes pal = t.palette;
        pal.resize(1024);
        k = Hash(pal.data(), pal.size(), k);
    }
    return k ? k : 1;
}

Bytes Dds(const Texture& t) {
    const char* four = t.dxt == 1 ? "DXT1" : t.dxt == 2 ? "DXT2" : t.dxt == 3 ? "DXT3" : t.dxt == 4 ? "DXT4" : "DXT5";
    uint32_t block = t.dxt == 1 ? 8 : 16;
    bool mips = t.levels.size() > 1;
    uint32_t h[32] = {};
    h[0] = 124;
    h[1] = 0x1 | 0x2 | 0x4 | 0x1000 | 0x80000 | (mips ? 0x20000 : 0);
    h[2] = t.height;
    h[3] = t.width;
    h[4] = uint32_t(DxtSize(t.width, t.height, block));
    h[6] = uint32_t(t.levels.size());
    h[18] = 32;   // pixel format size
    h[19] = 0x4;  // FourCC
    std::memcpy(&h[20], four, 4);
    h[26] = 0x1000 | (mips ? 0x8 | 0x400000 : 0);
    Bytes out(4 + 124);
    std::memcpy(out.data(), "DDS ", 4);
    std::memcpy(out.data() + 4, h, 124);
    for (const Bytes& l : t.levels) out.insert(out.end(), l.begin(), l.end());
    return out;
}

// the folder and file a .txd pairs with: levels/asylum/pak/models for modelsXBOX.txd and modelspc.txd
std::string Pair(const std::string& path) {
    std::string p = Lower(path);
    std::replace(p.begin(), p.end(), '\\', '/');
    for (const char* root : {"levels/", "pictures/"}) {
        size_t i = p.find(root);
        if (i != std::string::npos) {
            p = p.substr(i);
            break;
        }
    }
    if (p.rfind("levels/global/pictures/", 0) == 0) p = p.substr(14);
    size_t slash = p.rfind('/');
    std::string dir = slash == std::string::npos ? "" : p.substr(0, slash);
    std::string f = p.substr(slash + 1);
    if (f.size() > 4 && f.compare(f.size() - 4, 4, ".txd") == 0) f.resize(f.size() - 4);
    for (const char* tail : {"_xbox", "xbox", "_pc", "pc", "_ex", "_ep"}) {
        size_t n = std::strlen(tail);
        if (f.size() > n && f.compare(f.size() - n, n, tail) == 0) {
            f.resize(f.size() - n);
            break;
        }
    }
    return dir + "/" + f;
}

std::string Dir(const std::string& pair) { return pair.substr(0, pair.rfind('/')); }

// Xbox disc images (XDVDFS): a whole redump or the game partition

struct Disc {
    std::ifstream f;
    uint64_t base = 0;
    struct Entry {
        std::string name;
        uint64_t offset;
        uint32_t size;
    };
    std::vector<Entry> files;

    bool Open(const fs::path& p) {
        f.open(p, std::ios::binary);
        if (!f) return false;
        for (uint64_t b : {0ull, 0x18300000ull, 0x30600ull * 2048, 0x1FB20ull * 2048, 0x4100ull * 2048}) {
            char h[32] = {};
            f.seekg(std::streamoff(b + 32 * 2048));
            f.read(h, 32);
            if (f && std::memcmp(h, "MICROSOFT*XBOX*MEDIA", 20) == 0) {
                base = b;
                uint32_t root, size;
                std::memcpy(&root, h + 20, 4);
                std::memcpy(&size, h + 24, 4);
                Walk(root, size, "", 0);
                return true;
            }
            f.clear();
        }
        return false;
    }

    void Walk(uint32_t sector, uint32_t size, const std::string& prefix, int depth) {
        if (depth > 16 || size > (64u << 20)) return;
        Bytes d(size);
        f.seekg(std::streamoff(base + uint64_t(sector) * 2048));
        f.read(reinterpret_cast<char*>(d.data()), size);
        std::set<uint32_t> seen;
        Node(d, 0, prefix, depth, seen);
    }

    void Node(const Bytes& d, uint32_t off, const std::string& prefix, int depth, std::set<uint32_t>& seen) {
        size_t o = size_t(off) * 4;
        if (o + 14 > d.size() || !seen.insert(off).second || U16(d, o) == 0xFFFF) return;
        uint16_t left = U16(d, o), right = U16(d, o + 2);
        uint32_t start = U32(d, o + 4), size = U32(d, o + 8);
        uint8_t attr = d[o + 12], len = d[o + 13];
        std::string name(reinterpret_cast<const char*>(&d[o + 14]), std::min<size_t>(len, d.size() - o - 14));
        if (left) Node(d, left, prefix, depth, seen);
        if (attr & 0x10) {
            if (size) Walk(start, size, prefix + name + "/", depth + 1);
        } else {
            files.push_back({prefix + name, base + uint64_t(start) * 2048, size});
        }
        if (right) Node(d, right, prefix, depth, seen);
    }

    Bytes Read(const Entry& e) {
        Bytes d(e.size);
        f.seekg(std::streamoff(e.offset));
        f.read(reinterpret_cast<char*>(d.data()), e.size);
        return d;
    }
};

Bytes ReadFile(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return Bytes(std::istreambuf_iterator<char>(f), {});
}

bool EndsTxd(const std::string& n) { return n.size() > 4 && Lower(n.substr(n.size() - 4)) == ".txd"; }

std::wstring PickFolder() {
    std::wstring out;
    IFileOpenDialog* dlg = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg)))) {
        DWORD opts = 0;
        dlg->GetOptions(&opts);
        dlg->SetOptions(opts | FOS_PICKFOLDERS);
        dlg->SetTitle(L"Pick the HD texture pack's folder (or the PC Manhunt folder it was installed to)");
        IShellItem* item = nullptr;
        if (SUCCEEDED(dlg->Show(nullptr)) && SUCCEEDED(dlg->GetResult(&item))) {
            PWSTR path = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
                out = path;
                CoTaskMemFree(path);
            }
            item->Release();
        }
        dlg->Release();
    }
    return out;
}

int Fail(const char* msg) {
    std::printf("\n  %s\n\n  Press Enter to close.", msg);
    std::getchar();
    return 1;
}

}  // namespace

int wmain(int argc, wchar_t** argv) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    wchar_t self[MAX_PATH];
    GetModuleFileNameW(nullptr, self, MAX_PATH);
    fs::path here = fs::path(self).parent_path();
    std::printf("  Manhunt HD texture pack installer\n  ================================\n\n");

    fs::path pack = argc > 1 ? fs::path(argv[1]) : fs::path(PickFolder());
    // optional second argument: the disc image, when it is not in the assets folder
    fs::path iso_arg = argc > 2 ? fs::path(argv[2]) : fs::path();
    if (pack.empty() || !fs::is_directory(pack)) return Fail("No pack folder picked.");

    // the PC pack's textures by their .txd's pair, and by level folder for textures that moved between files
    std::map<std::string, std::map<std::string, Texture>> pcs, levels;
    size_t pc_files = 0;
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(pack, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
        if (!it->is_regular_file() || !EndsTxd(it->path().filename().string())) continue;
        std::string pair = Pair(fs::relative(it->path(), pack).generic_string());
        for (Texture& t : ReadTxd(ReadFile(it->path()))) {
            if (!t.dxt) continue;
            std::string n = Lower(t.name);
            levels[Dir(pair)][n] = t;
            pcs[pair][n] = std::move(t);
        }
        pc_files++;
    }
    std::printf("  Pack: %zu texture files in %ls\n", pc_files, pack.c_str());
    if (!pc_files) return Fail("That folder has no .txd texture files. Pick the pack's folder, or the folder the PC game was installed to.");

    // the Xbox game's .txd files: a disc image in assets, else the extracted files there
    fs::path assets = here / "assets";
    std::vector<std::pair<std::string, Bytes>> xbox;
    Disc disc;
    std::vector<fs::path> images;
    if (!iso_arg.empty()) images.push_back(iso_arg);
    for (auto& e : fs::directory_iterator(assets, ec))
        if (Lower(e.path().extension().string()) == ".iso") images.push_back(e.path());
    for (const fs::path& image : images) {
        if (disc.Open(image)) {
            fs::directory_entry e(image);
            std::printf("  Game: %ls\n", e.path().filename().c_str());
            for (auto& f : disc.files)
                if (EndsTxd(f.name)) xbox.emplace_back(f.name, disc.Read(f));
            break;
        }
    }
    if (xbox.empty())
        for (auto it = fs::recursive_directory_iterator(assets, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
            if (it->is_regular_file() && EndsTxd(it->path().filename().string()))
                xbox.emplace_back(fs::relative(it->path(), assets).generic_string(), ReadFile(it->path()));
    if (xbox.empty()) return Fail("The game was not found: put your Manhunt disc image (.iso) or its files in the assets folder first.");

    fs::path out = here / "textures" / "replacement";
    fs::create_directories(out, ec);
    size_t written = 0, smaller = 0, missing = 0;
    std::set<uint64_t> done;
    for (auto& [path, data] : xbox) {
        std::string pair = Pair(path);
        for (const Texture& t : ReadTxd(data)) {
            std::string n = Lower(t.name);
            const Texture* pc = nullptr;
            if (auto f = pcs.find(pair); f != pcs.end())
                if (auto g = f->second.find(n); g != f->second.end()) pc = &g->second;
            if (!pc)
                if (auto f = levels.find(Dir(pair)); f != levels.end())
                    if (auto g = f->second.find(n); g != f->second.end()) pc = &g->second;
            int format = XboxFormat(t);
            if (!pc || format < 0) {
                missing++;
                continue;
            }
            if (pc->width <= t.width && pc->height <= t.height) {
                smaller++;
                continue;
            }
            uint64_t key = Key(t, uint32_t(format));
            if (!done.insert(key).second) continue;
            std::string safe;
            for (char c : t.name) safe += std::isalnum(uint8_t(c)) || c == '-' || c == '.' ? c : '-';
            char name[160];
            std::snprintf(name, sizeof(name), "%ux%u_%016llx_%.40s.dds", t.width, t.height, (unsigned long long)key, safe.c_str());
            Bytes dds = Dds(*pc);
            std::ofstream(out / name, std::ios::binary).write(reinterpret_cast<const char*>(dds.data()), std::streamsize(dds.size()));
            written++;
        }
    }
    std::printf("\n  %zu HD textures written to %ls\n  (%zu were no sharper than the Xbox's, %zu Xbox textures have no PC version)\n",
                written, out.c_str(), smaller, missing);
    std::printf("\n  Done. Start Manhunt: the HD textures are used from now on (custom_textures in settings.toml turns them off).\n\n  Press Enter to close.");
    std::getchar();
    return 0;
}
