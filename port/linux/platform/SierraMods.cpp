// Read-only replacement of existing game assets. No code, scripts, whole images
// or writable paths are mounted. Everything except the selection is indexed
// before the first window or streaming thread starts.
#include "SierraMods.h"
#include "Core/TimeCycleSierra.h"
#include "platform.h"
#include "safe_replace.h"

#include <algorithm>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <map>
#include <set>
#include <stdint.h>
#include <strings.h>
#ifdef __SWITCH__
extern "C" {
#include <switch/crypto/sha256.h>
}
#endif
#include <stdlib.h>
#include <string>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#undef fopen
#undef getcwd
#undef chdir
#undef mkdir

namespace SierraMods {
namespace {

typedef std::string String;
typedef std::vector<String> Names;
typedef std::set<String> Selection;
typedef std::map<String, String> Paths;
typedef unsigned char Byte;
typedef std::vector<Byte> Bytes;

const unsigned Sector = 2048;
const unsigned Entry = 32; // VER2 directory: sector, size, actual size, name[24]
const unsigned MaxFiles = 32768;
const unsigned MaxPackages = 256;
const unsigned MaxDirectory = 65536;
const unsigned MaxTexture = 16 * 1024 * 1024;

struct Package {
    String name, key;
    int count;
    unsigned kinds;
    bool active;
};
struct Asset {
    String path;
    unsigned bytes, original, originalSize, sectors;
    unsigned packedSector; // 0 for loose files
    bool model;
};
typedef std::map<unsigned, Asset> Sectors;

struct Mounted {
    Bytes directory;
    Sectors assets;
    unsigned firstSector;
    FILE *pack;
    Mounted() : firstSector(0), pack(NULL) {}
    void Reset()
    {
        if (pack)
            fclose(pack);
        pack = NULL;
        directory.clear();
        assets.clear();
        firstSector = 0;
    }
    ~Mounted() { Reset(); }
};

const char *const imageNames[] = {"gta3", "gta_int", "cutscene", "player"};
const int Player = 3;
const int ImageCount = sizeof(imageNames) / sizeof(*imageNames);
Mounted mounted[ImageCount];
String root, statePath, editionTable;
std::vector<Package> packages;
Selection selected;
Paths overrides;
bool blocked, mountEdition, rejected, atLimit;
int editionTextures, editionModels;

String Lower(String s)
{
    for (size_t i = 0; i < s.size(); ++i)
        if (s[i] >= 'A' && s[i] <= 'Z')
            s[i] += 'a' - 'A';
    return s;
}

bool ByName(const String &a, const String &b)
{
    String left = Lower(a), right = Lower(b);
    return left == right ? a < b : left < right;
}

bool SafeComponent(const String &s)
{
    if (s.empty() || s[0] == '.' || s[0] == ' ' || s.size() > 96 ||
        s[s.size() - 1] == '.' || s[s.size() - 1] == ' ')
        return false;
    for (size_t i = 0; i < s.size(); ++i)
        if ((Byte)s[i] < 32 || (Byte)s[i] == 127 || strchr("/\\:\"<>|?*", s[i]))
            return false;
    return true;
}

bool Inspect(const String &path, struct stat &info)
{
#ifdef __SWITCH__
    // fsdev on FAT and exFAT has no symlinks.
    return stat(path.c_str(), &info) == 0;
#else
    return lstat(path.c_str(), &info) == 0 && !S_ISLNK(info.st_mode);
#endif
}

Names Children(const String &path, unsigned limit)
{
    Names result;
    struct stat st;
    if (!Inspect(path, st) || !S_ISDIR(st.st_mode))
        return result;
    DIR *dir = opendir(path.c_str());
    if (!dir)
        return result;
    while (result.size() < limit) {
        struct dirent *entry = readdir(dir);
        if (!entry)
            break;
        if (SafeComponent(entry->d_name))
            result.push_back(entry->d_name);
    }
    closedir(dir);
    std::sort(result.begin(), result.end(), ByName);
    return result;
}

String Current()
{
    char cwd[4096];
    if (!getcwd(cwd, sizeof(cwd)))
        return "";
    String path = Lower(cwd);
    if (path.empty() || path[path.size() - 1] != '/')
        path += '/';
    return path;
}

// CFileMgr sometimes changes to DATA or MODELS first, sometimes passes
// a full path. Only files within the original data directory can match.
String Key(const char *name)
{
    String s = Lower(name ? name : "");
    std::replace(s.begin(), s.end(), '\\', '/');
    if (s.empty())
        return "";
    if (s[0] != '/' && s.find(":/") == String::npos) {
        String cwd = Current();
        if (cwd.empty())
            return "";
        s = cwd + s;
    }
    if (s.compare(0, root.size(), root) != 0)
        return "";
    String key;
    for (size_t i = root.size(); i < s.size();) {
        size_t end = s.find('/', i);
        if (end == String::npos)
            end = s.size();
        String part = s.substr(i, end - i);
        i = end + 1;
        if (part.empty() || part == ".")
            continue;
        while (!part.empty() && part[part.size() - 1] == ' ')
            part.resize(part.size() - 1);
        if (!SafeComponent(part))
            return "";
        if (!key.empty())
            key += '/';
        key += part;
    }
    return key;
}

bool RecoverSelection()
{
    SierraFiles::Disk disk;
    const String pending = statePath + ".pending";
    int old = disk.state(pending);
    if (old <= 0)
        return old == 0;
    // Even an empty selection has a header. A zero-byte file can only
    // represent an incomplete write. Keep the last complete selection.
    if (old == 1)
        return disk.erase(pending);
    if (disk.state(statePath) == 1 && !disk.erase(statePath))
        return false;
    return SierraFiles::recover(disk, statePath);
}

bool ReadSelection(const String &path, Selection &result)
{
    struct stat st;
    if (!Inspect(path, st) || !S_ISREG(st.st_mode) || st.st_size > 65536)
        return false;
    FILE *file = fopen(path.c_str(), "rb");
    if (!file)
        return false;
    char line[128];
    Selection parsed;
    bool valid = fgets(line, sizeof(line), file) && !strcmp(line, "SierraMods 1\n");
    while (valid && fgets(line, sizeof(line), file)) {
        const size_t n = strlen(line);
        if (!n || line[n - 1] != '\n') {
            valid = false;
            break;
        }
        line[n - 1] = 0;
        valid = SafeComponent(line) && parsed.size() < MaxPackages;
        if (valid)
            parsed.insert(Lower(line));
    }
    valid = valid && !ferror(file);
    fclose(file);
    if (valid)
        result.swap(parsed);
    return valid;
}

bool SaveSelection(Selection &next)
{
    if (statePath.empty() || next.size() > MaxPackages)
        return false;
    String text("SierraMods 1\n");
    for (Selection::const_iterator it = next.begin(); it != next.end(); ++it)
        text += *it + "\n";
    String temp = statePath + ".new";
    SierraFiles::Disk disk;
    if (!RecoverSelection())
        return false;
    const int staged = disk.state(temp);
    if (staged < 0 || (staged && !disk.erase(temp)))
        return false;
    int fd = open(temp.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0644);
    if (fd < 0)
        return false;
    size_t written = 0;
    while (written < text.size()) {
        ssize_t n = write(fd, text.c_str() + written, text.size() - written);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            break;
        written += (size_t)n;
    }
    bool ok = written == text.size();
    if (ok && fsync(fd) != 0 && errno != ENOSYS && errno != EINVAL && errno != ENOTSUP)
        ok = false;
    if (close(fd) != 0)
        ok = false;
    Selection verified;
    if (!ok || !ReadSelection(temp, verified) || verified != next ||
        !SierraFiles::install(disk, temp, statePath, true)) {
        remove(temp.c_str());
        return false;
    }
    selected.swap(next);
    return true;
}

unsigned U16(const Byte *b) { return b[0] | ((unsigned)b[1] << 8); }
unsigned U32(const Byte *b) { return U16(b) | (U16(b + 2) << 16); }
void Put32(Byte *b, unsigned value)
{
    for (unsigned i = 0; i < 4; ++i)
        b[i] = (Byte)(value >> (8 * i));
}

// Read little-endian RenderWare chunk headers without packed casts. All
// consumed subchunks, including extensions, must fit in their parent.
struct Chunk {
    const Byte *data;
    unsigned size;
    Chunk(const Byte *p = NULL, unsigned n = 0) : data(p), size(n) {}
    bool Take(unsigned type, Chunk &child)
    {
        if (size < 12 || U32(data) != type || U32(data + 4) > size - 12)
            return false;
        child = Chunk(data + 12, U32(data + 4));
        data += child.size + 12;
        size -= child.size + 12;
        return true;
    }
    bool Extensions()
    {
        Chunk ext, plugin;
        while (size) {
            if (!Take(3, ext))
                return false;
            while (ext.size) {
                if (ext.size < 12 || U32(ext.data) == 0x510 || !ext.Take(U32(ext.data), plugin))
                    return false; // rwID_NATIVEDATAPLUGIN
            }
        }
        return true;
    }
};

bool PcRaster(Chunk raster)
{
    if (raster.size < 92)
        return false;
    const Byte *data = raster.data;
    const unsigned platform = U32(data);
    unsigned width = U16(data + 80), height = U16(data + 82);
    unsigned depth = data[84], levels = data[85];
    if ((platform != 8 && platform != 9) || !width || !height || width > 4096 || height > 4096 ||
        !levels || levels > 13 || !memchr(data + 8, 0, 32) || !memchr(data + 40, 0, 32))
        return false;
    // The port's D3D9 reader accepts BGRA/BGRX or DXT1/3/5. Its D3D8
    // reader accepts uncompressed rasters. Neither path here accepts palettes.
    const unsigned format = U32(data + 76);
    const bool dxt1 = format == 0x31545844;
    const bool dxt = dxt1 || format == 0x33545844 || format == 0x35545844;
    if (U32(data + 72) & 0x6000)
        return false;
    if (platform == 9) {
        if ((data[87] & 2) || (!dxt && format != 21 && format != 22))
            return false;
    } else if (data[87] || (depth != 16 && depth != 24 && depth != 32))
        return false;
    unsigned pos = 88;
    for (unsigned i = 0; i < levels; ++i) {
        if (raster.size - pos < 4)
            return false;
        unsigned bytes = U32(data + pos);
        pos += 4;
        unsigned expected = platform == 9 && dxt ?
            ((width + 3) / 4) * ((height + 3) / 4) * (dxt1 ? 8 : 16) :
            width * height * (platform == 9 ? 4 : depth / 8);
        // Some original PC DXT rasters store zero-length mip tails once
        // either axis is smaller than a 4x4 block. The port's D3D9 reader
        // reuses the preceding block in that case (texcreate.cpp).
        const bool tinyTail = i && platform == 9 && dxt && !bytes && (width < 4 || height < 4);
        if ((!tinyTail && bytes != expected) || bytes > raster.size - pos)
            return false;
        pos += bytes;
        if (width == 1 && height == 1 && i + 1 < levels)
            return false;
        width = std::max(1u, width >> 1);
        height = std::max(1u, height >> 1);
    }
    return pos == raster.size;
}

bool PcDictionary(Chunk dict)
{
    Chunk info, native, raster;
    if (!dict.Take(1, info) || info.size != 4 || U16(info.data + 2) > 2)
        return false;
    unsigned count = U16(info.data);
    if (!count || count > 4096)
        return false;
    for (unsigned i = 0; i < count; ++i)
        if (!dict.Take(0x15, native) || !native.Take(1, raster) ||
            !PcRaster(raster) || !native.Extensions())
            return false;
    return dict.Extensions();
}

bool PcGeometry(Chunk geometry)
{
    Chunk mesh, materials, list;
    if (!geometry.Take(1, mesh) || mesh.size < 16 || !geometry.Take(8, materials) ||
        !materials.Take(1, list) || list.size < 4 || !geometry.Extensions())
        return false;
    const unsigned flags = U32(mesh.data), faces = U32(mesh.data + 4);
    const unsigned vertices = U32(mesh.data + 8), morphs = U32(mesh.data + 12);
    const unsigned count = U32(list.data);
    if ((flags & 0x0f000000) || vertices > 65535 || faces > 65535 || !morphs ||
        morphs > 32 || count > 4096 || list.size != 4 + 4 * count)
        return false;
    unsigned sets = (flags >> 16) & 255;
    if (!sets)
        sets = (flags & 128) ? 2 : (flags & 4) ? 1 : 0;
    if (sets > 8)
        return false;
    unsigned pos = 16 + vertices * (sets * 8 + ((flags & 8) ? 4 : 0));
    if (pos > mesh.size || faces * 8 > mesh.size - pos)
        return false;
    for (unsigned i = 0; i < faces; ++i, pos += 8) {
        const Byte *tri = mesh.data + pos;
        if (U16(tri) >= vertices || U16(tri + 2) >= vertices || U16(tri + 6) >= vertices ||
            U16(tri + 4) >= count)
            return false;
    }
    for (unsigned i = 0; i < morphs; ++i) {
        if (mesh.size - pos < 24)
            return false;
        bool points = U32(mesh.data + pos + 16) != 0;
        bool normals = U32(mesh.data + pos + 20) != 0;
        if (!i && vertices && !points)
            return false;
        pos += 24 + vertices * 12 * (points + normals);
        if (pos > mesh.size)
            return false;
    }
    if (pos != mesh.size)
        return false;
    for (unsigned i = 0; i < count; ++i) {
        unsigned reference = U32(list.data + 4 + i * 4);
        if (reference == 0xffffffffu) {
            Chunk mat, info;
            if (!materials.Take(7, mat) || !mat.Take(1, info) || info.size < 16)
                return false;
        } else if (reference >= i)
            return false;
    }
    return !materials.size;
}

// RpClumpStreamRead indexes the frame list directly. RpLightStreamRead
// reads a fixed _rpLight using the stream-supplied byte count.
bool PcLight(Chunk &clump, unsigned frames)
{
    Chunk frame, light, fields;
    if (!clump.Take(1, frame) || frame.size != 4 || U32(frame.data) >= frames ||
        !clump.Take(0x12, light) || !light.Take(1, fields) || fields.size != 24 ||
        light.size < 12 || !light.Extensions())
        return false;
    const unsigned flags = U32(fields.data + 20);
    const unsigned type = flags >> 16;
    if ((flags & 0xfffc) || !(type == 1 || type == 2 || (type >= 128 && type <= 130)))
        return false;
    // Inspect IEEE-754 bits so fast-math cannot fold away the finite checks.
    for (unsigned i = 0; i < 20; i += 4)
        if ((U32(fields.data + i) & 0x7f800000) == 0x7f800000)
            return false;
    return U32(fields.data) <= 0x80000000u && // non-negative radius (including -0)
           (U32(fields.data + 16) & 0x7fffffff) <= 0x3f800000; // minusCosAngle
}

bool PcClump(Chunk clump)
{
    Chunk info, frames, geometries, entry, object;
    if (!clump.Take(1, info) || info.size != 12 || U32(info.data + 4) > 8192 || U32(info.data + 8) ||
        !clump.Take(0xe, frames) || !frames.Take(1, entry) || entry.size < 4)
        return false;
    unsigned atomics = U32(info.data), frameCount = U32(entry.data);
    if (!frameCount || frameCount > 8192 || !atomics || atomics > 8192 ||
        entry.size != 4 + frameCount * 56 || !frames.Extensions())
        return false;
    for (unsigned i = 0; i < frameCount; ++i) {
        unsigned parent = U32(entry.data + 4 + i * 56 + 48);
        if (parent != 0xffffffffu && parent >= i)
            return false;
    }
    if (!clump.Take(0x1a, geometries) || !geometries.Take(1, entry) || entry.size != 4)
        return false;
    unsigned count = U32(entry.data);
    if (!count || count > 8192)
        return false;
    for (unsigned i = 0; i < count; ++i)
        if (!geometries.Take(0xf, object) || !PcGeometry(object))
            return false;
    for (unsigned i = 0; i < atomics; ++i)
        if (!clump.Take(0x14, object) || !object.Take(1, entry) || entry.size != 16 ||
            U32(entry.data) >= frameCount || U32(entry.data + 4) >= count || !object.Extensions())
            return false;
    for (unsigned i = 0; i < U32(info.data + 4); ++i)
        if (!PcLight(clump, frameCount))
            return false;
    return !geometries.size && clump.size >= 12 && clump.Extensions();
}

bool Converted(const Byte *data, unsigned bytes, bool model, bool player)
{
    Chunk input(data, bytes), body;
    if (model && !player && bytes >= 12 && U32(data) == 0x2b) {
        Chunk dictionary;
        if (!input.Take(0x2b, dictionary))
            return false;
    }
    // PLAYER geometry loads all three consecutive clothing variants through
    // CFileLoader's complex hierarchy path. Other models require one clump.
    const unsigned chunks = model && player ? 3 : 1;
    for (unsigned i = 0; i < chunks; ++i)
        if (!input.Take(model ? 0x10 : 0x16, body) || !(model ? PcClump(body) : PcDictionary(body)))
            return false;
    // Only zero padding is allowed after the complete RenderWare stream.
    for (unsigned i = 0; i < input.size; ++i)
        if (input.data[i])
            return false;
    return true;
}

bool ValidContent(const String &path, unsigned bytes, bool rw, bool model, bool timecycle, bool player)
{
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return false;
    if (timecycle) {
        bool ok = SierraTimeCycle::ValidateMod(f, bytes);
        fclose(f);
        return ok;
    }
    Bytes buf(rw ? bytes : std::min(bytes, 256u));
    bool ok = fread(&buf[0], 1, buf.size(), f) == buf.size();
    fclose(f);
    if (!ok)
        return false;
    if (rw)
        return Converted(&buf[0], bytes, model, player);
    for (size_t i = 0; i < buf.size(); ++i)
        if (buf[i] < 32 && buf[i] != '\n' && buf[i] != '\r' && buf[i] != '\t')
            return false;
    return !(buf.size() >= 2 && buf[0] == 'M' && buf[1] == 'Z');
}

struct ImageIndex {
    Bytes raw;
    std::map<String, unsigned> byName;
    Sectors replacements;
    std::set<unsigned> duplicatePlayerSectors;
    int slot;
    unsigned capacity; // Largest sector count used to allocate the streaming pool
    bool attempted;
    ImageIndex() : slot(0), capacity(0), attempted(false) {}

    void Load()
    {
        if (attempted)
            return;
        attempted = true;
        String path = ResolvePath((String("models/") + imageNames[slot] + ".img").c_str());
        struct stat st;
        if (!Inspect(path, st) || !S_ISREG(st.st_mode) || st.st_size < 8 ||
            (unsigned long long)st.st_size > 0xffffffULL * Sector)
            return;
        FILE *f = fopen(path.c_str(), "rb");
        if (!f)
            return;
        Byte header[8];
        bool ok = fread(header, 1, 8, f) == 8 && !memcmp(header, "VER2", 4);
        unsigned count = ok ? U32(header + 4) : 0;
        if (count && count <= MaxDirectory && st.st_size >= (off_t)(8 + count * Entry)) {
            raw.resize(count * Entry);
            if (fread(&raw[0], Entry, count, f) != count)
                raw.clear();
        }
        fclose(f);
        if (raw.empty())
            return;
        unsigned limit = (unsigned)(((unsigned long long)st.st_size + Sector - 1) / Sector);
        mounted[slot].firstSector = limit;
        std::set<unsigned> playerSectors;
        for (unsigned i = 0; i < count; ++i) {
            const Byte *entry = &raw[i * Entry];
            const unsigned size = U16(entry + 6) ? U16(entry + 6) : U16(entry + 4);
            unsigned pos = U32(entry);
            if (!size || pos >= limit || size > limit - pos)
                continue;
            if (slot == Player && !playerSectors.insert(pos).second)
                duplicatePlayerSectors.insert(pos);
            capacity = std::max(capacity, U16(entry + 4));
            const char *name = (const char *)entry + 8;
            const char *end = (const char *)memchr(name, 0, 24);
            if (!end || end - name <= 4)
                continue;
            const String ext = Lower(String(end - 4, 4));
            if (ext == ".txd" || ext == ".dff")
                byName.insert(std::make_pair(Lower(name), i));
        }
    }

    bool Replace(const String &name, const String &path, unsigned bytes, bool mount, unsigned packed,
                 unsigned playerLimit)
    {
        Load();
        std::map<String, unsigned>::const_iterator it = byName.find(name);
        if (it == byName.end())
            return false;
        const Byte *entry = &raw[it->second * Entry];
        const unsigned original = U16(entry + 6) ? U16(entry + 6) : U16(entry + 4);
        const unsigned requested = (bytes + Sector - 1) / Sector;
        const unsigned sectors = std::max(original, requested);
        const bool model = name.substr(name.size() - 4) == ".dff";
        // Keep the original PLAYER sector address and length even when a
        // clothing request comes from an unmodified directory. Reject aliases.
        if (slot == Player && model &&
            (requested != original || !U32(entry) || duplicatePlayerSectors.count(U32(entry))))
            return false;
        // PLAYER is not part of CStreaming::LoadCdDirectory's size calculation.
        if (slot == Player && sectors > std::max(original, playerLimit))
            return false;
        if (mount) {
            Asset item;
            item.path = path;
            item.bytes = bytes;
            item.original = U32(entry);
            item.originalSize = original;
            item.sectors = sectors;
            item.model = model;
            item.packedSector = packed;
            replacements[it->second] = item;
        }
        return true;
    }

    void Mount()
    {
        if (replacements.empty())
            return;
        Mounted &image = mounted[slot];
        Bytes &directory = image.directory;
        const unsigned count = (unsigned)raw.size() / Entry;
        const bool linked = slot != Player;
        directory.reserve(8 + raw.size() + (linked ? 2 * replacements.size() * Entry : 0));
        directory.resize(8);
        memcpy(&directory[0], "VER2", 4);
        unsigned next = image.firstSector;
        for (unsigned i = 0; i < count; ++i) {
            Byte *entry = &raw[i * Entry];
            Sectors::const_iterator it = replacements.find(i);
            if (slot == Player && it != replacements.end() && it->second.model) {
                image.assets[it->second.original] = it->second;
                directory.insert(directory.end(), entry, entry + Entry);
                continue;
            }
            if (it == replacements.end() || next >= 0x1000000 || it->second.sectors > 0x1000000 - next) {
                if (it != replacements.end())
                    rejected = true;
                directory.insert(directory.end(), entry, entry + Entry);
                continue;
            }
            // Empty records break CStreaming's read-ahead links. PLAYER instead
            // has a fixed-size directory and requests one asset by key each time.
            if (linked)
                directory.insert(directory.end(), Entry, (Byte)0);
            Put32(entry, next);
            Put32(entry + 4, it->second.sectors);
            directory.insert(directory.end(), entry, entry + Entry);
            if (linked)
                directory.insert(directory.end(), Entry, (Byte)0);
            image.assets[next] = it->second;
            next += it->second.sectors;
        }
        Put32(&directory[4], (unsigned)(directory.size() - 8) / Entry);
    }
};

struct Catalogue {
    ImageIndex images[ImageCount];
    Selection resources;
    Catalogue()
    {
        for (int i = 0; i < ImageCount; ++i)
            images[i].slot = i;
    }
    void Count(const String &key, bool model)
    {
        if (resources.insert(key).second) {
            if (model) ++editionModels;
            else ++editionTextures;
        }
    }
    bool Replace(int slot, const String &name, const String &path, unsigned bytes, bool active,
                 bool edition, unsigned packed = 0)
    {
        if (slot == Player)
            images[0].Load();
        if (!images[slot].Replace(name, path, bytes, active, packed, images[0].capacity))
            return false;
        if (edition)
            Count(String(imageNames[slot]) + "/" + name, name.substr(name.size() - 4) == ".dff");
        return true;
    }
};

// A directory fingerprint is an indexing hint, never permission to pass an
// unchecked payload to RenderWare. Only the four built-in records can match.
#include "SierraEditionIndex.h"

#ifndef __SWITCH__
static uint32_t Rotate(uint32_t x, unsigned n) { return (x >> n) | (x << (32 - n)); }

// The host tool and Linux port use the same SHA-256 digest without linking
// extra libraries. On Switch the hardware helper comes from libounce.
static void HashTable(Byte *digest, const Bytes &table)
{
    static const uint32_t k[64] = {
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
        0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
        0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
        0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
        0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
    };
    uint32_t state[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
                       0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    const size_t padded = (table.size() + 72) & ~(size_t)63;
    for (size_t offset = 0; offset < padded; offset += 64) {
        uint32_t w[64] = {0};
        for (unsigned j = 0; j < 64; ++j) {
            const size_t position = offset + j;
            Byte v = position < table.size() ? table[position] : position == table.size() ? 128 : 0;
            w[j / 4] |= (uint32_t)v << (24 - 8 * (j % 4));
        }
        // Directory size is bounded by 65,536 entries of 32 bytes.
        if (offset + 64 == padded)
            w[15] = (uint32_t)table.size() * 8;
        for (unsigned i = 16; i < 64; ++i) {
            uint32_t x = w[i - 15], y = w[i - 2];
            w[i] = w[i - 16] + (Rotate(x, 7) ^ Rotate(x, 18) ^ (x >> 3)) +
                   w[i - 7] + (Rotate(y, 17) ^ Rotate(y, 19) ^ (y >> 10));
        }
        uint32_t a=state[0], b=state[1], c=state[2], d=state[3];
        uint32_t e=state[4], f=state[5], g=state[6], h=state[7];
        for (unsigned i = 0; i < 64; ++i) {
            uint32_t t = h + (Rotate(e,6) ^ Rotate(e,11) ^ Rotate(e,25)) +
                         ((e & f) ^ (~e & g)) + k[i] + w[i];
            uint32_t u = (Rotate(a,2) ^ Rotate(a,13) ^ Rotate(a,22)) +
                         ((a & b) ^ (a & c) ^ (b & c));
            h=g; g=f; f=e; e=d+t; d=c; c=b; b=a; a=t+u;
        }
        state[0]+=a; state[1]+=b; state[2]+=c; state[3]+=d;
        state[4]+=e; state[5]+=f; state[6]+=g; state[7]+=h;
    }
    for (unsigned i = 0; i < 32; ++i)
        digest[i] = (Byte)(state[i / 4] >> (24 - 8 * (i % 4)));
}
#endif

bool BuiltIn(int slot, unsigned sectors, unsigned count, const Bytes &table)
{
#ifdef SIERRA_COLD_INDEX
    return false;
#else
    const EditionIndex &record = knownEdition[slot];
    if (sectors != record.sectors || count != record.entries || strcmp(record.name, imageNames[slot]))
        return false;
    Byte digest[32];
#ifdef __SWITCH__
    sha256CalculateHash(digest, &table[0], table.size());
#else
    HashTable(digest, table);
#endif
    return !memcmp(digest, record.hash, sizeof(digest));
#endif
}

// A cache hit avoids walking every chunk in a large edition at every boot.
// Never take paths, offsets or sizes from the cache. Validate the actual data
// again on the CD worker before passing it on, even after a hit.
unsigned Fingerprint(const Byte *data, size_t size)
{
    unsigned h = 2166136261u;
    for (size_t i = 0; i < size; ++i)
        h = (h ^ data[i]) * 16777619u;
    return h;
}

bool CachedValidity(const String &path, Bytes &cache)
{
    FILE *f = fopen(path.c_str(), "rb");
    if (!f)
        return false;
    Bytes prior(cache.size());
    bool ok = fread(&prior[0], 1, prior.size(), f) == prior.size() && fgetc(f) == EOF &&
              !memcmp(&prior[0], &cache[0], 28) &&
              Fingerprint(&prior[0], prior.size() - 4) == U32(&prior[prior.size() - 4]);
    fclose(f);
    if (ok)
        prior.swap(cache);
    return ok;
}

void CacheValidity(const String &path, Bytes &cache)
{
    Put32(&cache[cache.size() - 4], Fingerprint(&cache[0], cache.size() - 4));
    SierraFiles::Disk disk;
    const String temp = path + ".new";
    if (!SierraFiles::recover(disk, path))
        return;
    int old = disk.state(temp);
    if (old < 0 || (old && !disk.erase(temp)))
        return;
    int fd = open(temp.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0644);
    if (fd < 0)
        return;
    bool ok = write(fd, &cache[0], cache.size()) == (ssize_t)cache.size();
    if (close(fd) != 0)
        ok = false;
    if (!ok || !SierraFiles::install(disk, temp, path, true))
        remove(temp.c_str());
}

struct PackedEntry {
    unsigned sector, blocks, index;
    String name;
    bool model;
    bool operator<(const PackedEntry &other) const { return sector < other.sector; }
};

bool LoadPack(Catalogue &catalogue, int slot, FILE *file, const struct stat &st)
{
    if (st.st_size < (off_t)Sector || st.st_size % Sector ||
        (unsigned long long)st.st_size > 0xffffffULL * Sector)
        return false;
    Byte header[8];
    if (fread(header, 1, 8, file) != 8 || memcmp(header, "VER2", 4))
        return false;
    unsigned count = U32(header + 4);
    if (!count || count > MaxDirectory || st.st_size < (off_t)(8 + count * Entry))
        return false;
    Bytes table(count * Entry);
    if (fread(&table[0], Entry, count, file) != count)
        return false;
    const unsigned limit = (unsigned)(st.st_size / Sector);
    const unsigned first = (8 + count * Entry + Sector - 1) / Sector;
    std::vector<PackedEntry> entries;
    Selection seen;
    for (unsigned i = 0; i < count; ++i) {
        const Byte *record = &table[i * Entry];
        PackedEntry item;
        item.index = i;
        item.sector = U32(record);
        item.blocks = U16(record + 4);
        const char *name = (const char *)record + 8;
        if (!item.blocks || item.sector < first || item.sector >= limit || item.blocks > limit - item.sector ||
            item.blocks > MaxTexture / Sector || U16(record + 6) || !memchr(name, 0, 24) ||
            !SafeComponent(name) || strlen(name) <= 4) {
            rejected = true;
            continue;
        }
        item.name = Lower(name);
        String ext = item.name.substr(item.name.size() - 4);
        item.model = ext == ".dff";
        if ((!item.model && ext != ".txd") || !seen.insert(item.name).second) {
            rejected = true;
            continue;
        }
        entries.push_back(item);
    }
    std::sort(entries.begin(), entries.end());
    unsigned next = first;
    for (size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].sector < next)
            return false;
        next = entries[i].sector + entries[i].blocks;
    }
    const String cachePath = String(PortUserDirectory()) + "/Sierra-" + imageNames[slot] + ".idx";
    Bytes validity(28 + count + 4, 0);
    memcpy(&validity[0], "SRW3", 4);
    Put32(&validity[4], limit);
    Put32(&validity[8], (unsigned)st.st_mtime);
    Put32(&validity[12], (unsigned)((unsigned long long)st.st_mtime >> 32));
    Put32(&validity[16], Fingerprint(&table[0], table.size()));
    Put32(&validity[20], count);
    Put32(&validity[24], (unsigned)slot);
    const bool cacheable = st.st_mtime > 0 && limit >= 4096;
    bool known = BuiltIn(slot, limit, count, table);
    bool cached = known || (cacheable && CachedValidity(cachePath, validity));
    if (getenv("GTASA_PORT_TRACE"))
        fprintf(stderr, "SierraMods: %s index=%s entries=%u\n", imageNames[slot],
                known ? "compiled" : cached ? "local" : "scan", count);
    Bytes bytes;
    bool used = false;
    off_t position = -1;
    for (size_t i = 0; i < entries.size(); ++i) {
        const PackedEntry &e = entries[i];
        unsigned len = e.blocks * Sector;
        Byte &valid = validity[28 + e.index];
        if (known)
            valid = 1;
        if (!cached) {
            off_t offset = (off_t)e.sector * Sector;
            bytes.resize(len);
            if ((offset != position && fseeko(file, offset, SEEK_SET) != 0) ||
                fread(&bytes[0], 1, len, file) != len) {
                rejected = true;
                return used;
            }
            position = offset + len;
            valid = Converted(&bytes[0], len, e.model, slot == Player) ? 1 : 0;
        }
        if (valid != 1 || !catalogue.Replace(slot, e.name, "", len, mountEdition, true, e.sector))
            rejected = true;
        else
            used = true;
    }
    if (cacheable && !cached)
        CacheValidity(cachePath, validity);
    return used;
}

void LoadPacks(Catalogue &catalogue, const String &models)
{
    struct stat st;
    if (!Inspect(models, st) || !S_ISDIR(st.st_mode))
        return;
    Names names = Children(models, MaxFiles);
    bool seen[ImageCount] = {false};
    for (size_t i = 0; i < names.size(); ++i) {
        for (int slot = 0; slot < ImageCount; ++slot) {
            if (Lower(names[i]) != String(imageNames[slot]) + ".img")
                continue;
            // Host filesystems may allow both GTA3.IMG and gta3.img.
            // Every packed sector must belong to exactly one open stream.
            if (seen[slot]) {
                rejected = true;
                continue;
            }
            seen[slot] = true;
            const String file = models + "/" + names[i];
            if (!Inspect(file, st) || !S_ISREG(st.st_mode)) {
                rejected = true;
                continue;
            }
            FILE *f = fopen(file.c_str(), "rb");
            if (!f) {
                rejected = true;
                continue;
            }
            const bool ok = LoadPack(catalogue, slot, f, st);
            if (!ok)
                rejected = true;
            if (ok && mountEdition)
                mounted[slot].pack = f;
            else
                fclose(f);
        }
    }
}

bool AddAsset(Catalogue &catalogue, const String &key, const String &file, off_t size,
              bool active, bool edition)
{
    if (size <= 0 || size > (off_t)MaxTexture)
        return false;
    size_t dot = key.rfind('.');
    if (dot == String::npos)
        return false;
    String ext = key.substr(dot);
    const bool model = ext == ".dff";
    const bool rw = key.compare(0, 7, "models/") == 0 && (ext == ".txd" || model);
    const bool lighting = key == "data/timecyc.dat";
    if (!rw) {
        if ((edition && !lighting) || key.compare(0, 5, "data/") || size > 4 * 1024 * 1024 ||
            (ext != ".dat" && ext != ".ide" && ext != ".ipl" && ext != ".cfg" && ext != ".zon"))
            return false;
        if (key == "data/default.dat" || key.compare(0, 8, "data/gta") == 0)
            return false;
    }
    const unsigned bytes = (unsigned)size;
    if (!ValidContent(file, bytes, rw, model, lighting, key.compare(0, 14, "models/player/") == 0))
        return false;
    if (rw) {
        for (int i = 0; i < ImageCount; ++i) {
            String prefix = String("models/") + imageNames[i] + "/";
            if (key.compare(0, prefix.size(), prefix) == 0)
                return catalogue.Replace(i, key.substr(prefix.size()), file, bytes, active, edition);
        }
        // Keep the original shorthand for loose GTA3 texture replacements.
        if (!edition && !model && key.find('/', 7) == String::npos &&
            catalogue.Replace(0, key.substr(7), file, bytes, active, false))
            return true;
        if (model)
            return false;
    }
    struct stat original;
    if (!Inspect(ResolvePath(key.c_str()), original) || !S_ISREG(original.st_mode))
        return false;
    if (edition) {
        if (lighting)
            editionTable = file;
        else
            catalogue.Count(key, false);
    }
    if (active)
        overrides[key] = file;
    return true;
}

void Scan(Catalogue &catalogue, Package &pkg, const String &path, const String &prefix,
          unsigned depth, unsigned &budget, bool edition)
{
    if (depth > 8 || !budget || path.size() > 900)
        return;
    Names names = Children(path, budget);
    for (size_t i = 0; i < names.size() && budget; ++i) {
        --budget;
        String name = Lower(names[i]);
        if ((!depth && name != "data" && name != "models") ||
            name == "script" || name == "scripts" || name == "user" || name == "mods")
            continue;
        String file = path + "/" + names[i];
        struct stat st;
        if (!Inspect(file, st))
            continue;
        String key = prefix + name;
        if (S_ISDIR(st.st_mode))
            Scan(catalogue, pkg, file, key + "/", depth + 1, budget, edition);
        else if (S_ISREG(st.st_mode)) {
            if (AddAsset(catalogue, key, file, st.st_size, pkg.active, edition)) {
                ++pkg.count;
                if (key == "data/timecyc.dat") pkg.kinds |= Lighting;
                else if (key.size() >= 4 && key.substr(key.size() - 4) == ".dff") pkg.kinds |= Models;
                else if (key.compare(0, 7, "models/") == 0) pkg.kinds |= Textures;
                else pkg.kinds |= Data;
            } else if (edition && (key == "data/timecyc.dat" || (key.size() >= 4 &&
                    (key.substr(key.size() - 4) == ".txd" || key.substr(key.size() - 4) == ".dff"))))
                rejected = true;
        }
    }
}

bool Valid(int index) { return index >= 0 && (size_t)index < packages.size(); }
} // namespace

void Init(int profile)
{
    packages.clear();
    selected.clear();
    overrides.clear();
    for (int slot = 0; slot < ImageCount; ++slot)
        mounted[slot].Reset();
    statePath.clear();
    blocked = rejected = mountEdition = atLimit = false;
    editionTextures = editionModels = 0;
    editionTable.clear();
    root = Current();
    if (root.empty())
        return;
    statePath = String(PortUserDirectory()) + "/SierraMods.cfg";
    if (RecoverSelection())
        ReadSelection(statePath, selected);
    char cwd[4096];
    if (!getcwd(cwd, sizeof(cwd)))
        return;
    String base(cwd);
    if (!base.empty() && base[base.size() - 1] != '/')
        base += '/';
    String folder = base + ResolvePath("mods");
    struct stat st;
    blocked = Inspect(ResolvePath("mods/DISABLE"), st) && S_ISREG(st.st_mode);
    mountEdition = profile == 2 && !blocked;
    Catalogue catalogue;
    const String edition = base + ResolvePath("editions/ps2");
    if (Inspect(base + ResolvePath("editions"), st) && S_ISDIR(st.st_mode) &&
        Inspect(edition, st) && S_ISDIR(st.st_mode)) {
        LoadPacks(catalogue, base + ResolvePath("editions/ps2/models"));
        Package visual;
        visual.count = 0;
        visual.kinds = 0;
        visual.active = mountEdition;
        unsigned limit = MaxFiles;
        Scan(catalogue, visual, edition, "", 0, limit, true);
        if (!limit)
            rejected = true;
    }

    Names names = Children(folder, MaxFiles);
    Selection seen;
    unsigned budget = MaxFiles;
    for (size_t i = 0; i < names.size() && packages.size() < MaxPackages && budget; ++i) {
        String path = folder + "/" + names[i];
        if (!Inspect(path, st) || !S_ISDIR(st.st_mode))
            continue;
        Package pkg;
        pkg.name = names[i];
        pkg.key = Lower(pkg.name);
        if (!seen.insert(pkg.key).second)
            continue;
        pkg.active = !blocked && selected.count(pkg.key);
        pkg.count = 0;
        pkg.kinds = 0;
        Scan(catalogue, pkg, path, "", 0, budget, false);
        if (pkg.count)
            packages.push_back(pkg);
    }
    atLimit = !budget || packages.size() == MaxPackages || names.size() == MaxFiles;
    for (int slot = 0; slot < ImageCount; ++slot)
        catalogue.images[slot].Mount();
    if (getenv("GTASA_PORT_TRACE"))
        fprintf(stderr, "SierraMods: %d packs, %u loose files, blocked=%d, edition=%d TXD=%d DFF=%d timecyc=%d partial=%d\n",
                Count(), (unsigned)overrides.size(), blocked, EditionActive(), EditionTextures(),
                EditionModels(), EditionLightingActive(), EditionPartial());
}

int EditionTextures() { return editionTextures; }
int EditionModels() { return editionModels; }
bool EditionLighting() { return !editionTable.empty(); }
bool EditionLightingActive()
{
    Paths::const_iterator it = overrides.find("data/timecyc.dat");
    return mountEdition && EditionLighting() && it != overrides.end() && it->second == editionTable;
}
bool EditionAvailable() { return editionTextures || editionModels || EditionLighting(); }
bool EditionActive() { return mountEdition && EditionAvailable(); }
bool EditionPartial()
{
    return rejected || (EditionAvailable() && (!editionTextures || !editionModels || !EditionLighting()));
}

int Count() { return (int)packages.size(); }
const char *Name(int index) { return Valid(index) ? packages[index].name.c_str() : ""; }
bool Enabled(int index) { return Valid(index) && selected.count(packages[index].key); }
bool Active(int index) { return Valid(index) && packages[index].active; }
int Files(int index) { return Valid(index) ? packages[index].count : 0; }
unsigned Kinds(int index) { return Valid(index) ? packages[index].kinds : 0; }
bool AtLimit() { return atLimit; }
bool Blocked() { return blocked; }

bool Toggle(int index)
{
    if (!Valid(index))
        return false;
    Selection next = selected;
    if (!next.erase(packages[index].key))
        next.insert(packages[index].key);
    return SaveSelection(next);
}

bool DisableAll()
{
    Selection none;
    return SaveSelection(none);
}

bool Pending()
{
    if (!blocked)
        for (int i = 0; i < Count(); ++i)
            if (Enabled(i) != Active(i))
                return true;
    return false;
}

const char *Override(const char *name)
{
    if (overrides.empty() || !name || !strchr(name, '.'))
        return NULL;
    Paths::const_iterator it = overrides.find(Key(name));
    return it != overrides.end() ? it->second.c_str() : NULL;
}

int ImageSlot(const char *name)
{
    const char *suffix = name ? strrchr(name, '.') : NULL;
    if (!suffix || strncasecmp(suffix, ".img", 4))
        return -1;
    String key;
    for (int i = 0; i < ImageCount; ++i) {
        if (mounted[i].assets.empty())
            continue;
        if (key.empty())
            key = Key(name);
        if (key == String("models/") + imageNames[i] + ".img")
            return i;
    }
    return -1;
}

FILE *OpenDirectory(const char *name)
{
    const int slot = ImageSlot(name);
    if (slot < 0)
        return NULL;
    Bytes &directory = mounted[slot].directory;
    // CStreaming reads only the VER2 header and records through stdio.
    // Asset bytes go through the CD worker, never through this stream.
    return fmemopen(&directory[0], directory.size(), "rb");
}

void ReadAsset(int slot, unsigned sector, void *buffer, size_t &bytes, off_t &offset)
{
    if (slot < 0 || slot >= ImageCount)
        return;
    Mounted &image = mounted[slot];
    if (slot != Player && sector < image.firstSector)
        return;
    Sectors::const_iterator found = image.assets.find(sector);
    if (found == image.assets.end())
        return;
    const Asset &item = found->second;
    if (bytes != (size_t)item.sectors * Sector)
        return;
    // The single CD worker owns the edition's open file while the game is
    // running. Do not reopen an IMG for each asset or seek the base handle.
    FILE *file = item.packedSector ? image.pack : fopen(item.path.c_str(), "rb");
    if (file) {
        clearerr(file);
        bool ok = (!item.packedSector || fseeko(file, (off_t)item.packedSector * Sector, SEEK_SET) == 0) &&
                  fread(buffer, 1, item.bytes, file) == item.bytes &&
                  Converted((const Byte *)buffer, item.bytes, item.model, slot == Player);
        if (!item.packedSector)
            fclose(file);
        if (ok) {
            memset((Byte *)buffer + item.bytes, 0, bytes - item.bytes);
            bytes = 0;
            return;
        }
    }
    // A package removed after startup cannot turn the next read into a
    // request beyond EOF. Use exactly the old sectors and clear any padding.
    memset(buffer, 0, bytes);
    bytes = (size_t)item.originalSize * Sector;
    offset = (off_t)item.original * Sector;
}
} // namespace SierraMods
