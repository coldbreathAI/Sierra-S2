// Standalone read-only audit. Including this unit exercises the production
// parser and exposes its private sector map only in this test executable.
#include "SierraMods.cpp"

static std::string auditUser;
const char *PortUserDirectory() { return auditUser.c_str(); }
unsigned long long portRateCdWait, portRateCdBytes;
unsigned portRateCdReads;
bool portRateTrace;
unsigned long long PortNanoseconds() { return 0; }
void PortWaitNote(const char *, const void *) {}

namespace {
using namespace SierraMods;

unsigned failed, compared;
unsigned long long comparedBytes;
bool all;

void Reject(const String &name, const String &reason)
{
    fprintf(stderr, "REJECT %s: %s\n", name.c_str(), reason.c_str());
    ++failed;
}

String Explain(const Byte *p, unsigned bytes, bool model)
{
    Chunk input(p, bytes), body, info, item, sub, raster;
    if (model && bytes >= 12 && U32(p) == 0x2b && !input.Take(0x2b, item))
        return "UV dictionary length";
    if (!input.Take(model ? 0x10 : 0x16, body))
        return "missing or truncated RenderWare root";
    if ((model && PcClump(body)) || (!model && PcDictionary(body)))
        return "nonzero trailing data";
    if (!body.Take(1, info))
        return "missing struct";
    char text[256];
    if (!model) {
        if (info.size != 4 || U16(info.data + 2) > 2)
            return "dictionary header or device";
        for (unsigned i = 0; i < U16(info.data); ++i) {
            if (!body.Take(0x15, item) || !item.Take(1, raster))
                return "missing native texture or raster";
            if (!PcRaster(raster)) {
                if (raster.size < 92)
                    return "truncated raster";
                const Byte *r = raster.data;
                snprintf(text, sizeof(text),
                         "raster %u platform=%u format=%08x d3d=%08x %ux%u depth=%u levels=%u flags=%u bytes=%u mip=%u",
                         i, U32(r), U32(r+72), U32(r+76), U16(r+80), U16(r+82),
                         r[84], r[85], r[87], raster.size, U32(r+88));
                return text;
            }
            if (!item.Extensions())
                return "invalid texture extensions";
        }
        return "dictionary count or extensions";
    }
    if (info.size != 12 || U32(info.data + 4) > 8192 || U32(info.data + 8))
        return "clump structure, unsupported camera or light count";
    if (!body.Take(0xe, item) || !item.Take(1, sub) || sub.size < 4 || !item.Extensions())
        return "frame list or its extensions";
    unsigned frames = U32(sub.data);
    if (frames > 8192 || sub.size != 4 + 56 * frames)
        return "frame count or size";
    for (unsigned i = 0; i < frames; ++i) {
        unsigned parent = U32(sub.data + 4 + i * 56 + 48);
        if (parent != 0xffffffffu && parent >= i)
            return "frame parent order";
    }
    if (!body.Take(0x1a, item) || !item.Take(1, sub) || sub.size != 4)
        return "geometry list";
    unsigned geometries = U32(sub.data);
    for (unsigned i = 0; i < geometries; ++i) {
        if (!item.Take(0xf, sub))
            return "geometry count";
        if (!PcGeometry(sub)) {
            if (!sub.Take(1, raster) || raster.size < 16)
                return "missing geometry struct";
            const Byte *r = raster.data;
            snprintf(text, sizeof(text), "geometry %u flags=%08x faces=%u vertices=%u morphs=%u size=%u",
                     i, U32(r), U32(r+4), U32(r+8), U32(r+12), raster.size);
            return text;
        }
    }
    for (unsigned i = 0; i < U32(info.data); ++i)
        if (!body.Take(0x14, item) || !item.Take(1, sub) || sub.size != 16 ||
            U32(sub.data) >= frames || U32(sub.data + 4) >= geometries || !item.Extensions())
            return "clump atomic list, frame/geometry reference or extensions";
    for (unsigned i = 0; i < U32(info.data + 4); ++i)
        if (!PcLight(body, frames))
            return "light frame, fields or extensions";
    return "clump count or extensions";
}

void CheckDirectory(int slot, const ImageIndex &base)
{
    const String name = String("models/") + imageNames[slot] + ".img";
    const Mounted &m = mounted[slot];
    if (m.assets.empty())
        return;
    FILE *f = gtasa_fopen(name.c_str(), "rb");
    Byte header[8];
    const unsigned expect = (unsigned)(base.raw.size() / Entry + (slot == Player ? 0 : m.assets.size() * 2));
    if (!f || fread(header, 1, 8, f) != 8 || memcmp(header, "VER2", 4) || U32(header + 4) != expect) {
        if (f)
            fclose(f);
        Reject(name, "virtual directory size");
        return;
    }
    Bytes actual(expect * Entry);
    bool ok = fread(&actual[0], Entry, expect, f) == expect;
    fclose(f);
    unsigned n = 0, mapped = 0;
    for (unsigned i = 0; ok && i < expect; ++i) {
        const Byte *record = &actual[i * Entry];
        if (!record[8] && !U32(record) && !U32(record + 4) && slot != Player)
            continue;
        if ((size_t)n * Entry >= base.raw.size()) {
            ok = false;
            break;
        }
        const Byte *source = &base.raw[n++ * Entry];
        Sectors::const_iterator it = m.assets.find(U32(record));
        if (it == m.assets.end()) {
            ok = !memcmp(record, source, Entry);
            continue;
        }
        ++mapped;
        ok = !memcmp(record + 8, source + 8, 24) && U32(source) == it->second.original &&
             U32(record + 4) == it->second.sectors;
        if (slot != Player)
            ok = ok && i > 0 && i + 1 < expect && !record[8 - (int)Entry] && !record[8 + Entry];
    }
    if (!ok || (size_t)n * Entry != base.raw.size() || mapped != m.assets.size())
        Reject(name, "virtual directory order, links or sector assignment");
}

void CheckPack(int slot, const String &path, FILE *image)
{
    Byte header[8];
    if (fread(header, 1, 8, image) != 8 || memcmp(header, "VER2", 4) ||
        !U32(header + 4) || U32(header + 4) > MaxDirectory) {
        Reject(path, "VER2 header");
        return;
    }
    unsigned count = U32(header + 4);
    Bytes table(count * Entry);
    if (fread(&table[0], Entry, count, image) != count) {
        Reject(path, "truncated directory");
        return;
    }
    const unsigned before = failed;
    const unsigned prior = compared;
    ImageIndex base;
    base.slot = slot;
    base.Load();
    CheckDirectory(slot, base);
    unsigned maxPlayer = 0;
    if (slot == Player) {
        ImageIndex main;
        main.Load();
        maxPlayer = main.capacity;
    }
    typedef std::map<unsigned, unsigned> Map;
    Map virtualSectors;
    Mounted &mount = mounted[slot];
    for (Sectors::const_iterator it = mount.assets.begin(); it != mount.assets.end(); ++it)
        if (it->second.packedSector)
            virtualSectors[it->second.packedSector] = it->first;
    Bytes source, actual;
    unsigned skipped = 0;
    for (unsigned i = 0; i < count; ++i) {
        const Byte *record = &table[i * Entry];
        unsigned original = U32(record), blocks = U16(record + 4), length = blocks * Sector;
        const char *entry = (const char *)record + 8;
        if (!memchr(entry, 0, 24) || strlen(entry) < 5) {
            Reject(path, "invalid IMG name");
            continue;
        }
        const String key = Lower(entry), name = String(imageNames[slot]) + "/" + key;
        bool model = key.substr(key.size() - 4) == ".dff";
        if (!base.byName.count(key)) {
            Reject(name, "no matching base slot");
            continue;
        }
        if (!blocks || U16(record + 6) || length > MaxTexture) {
            Reject(name, "size or realSize");
            continue;
        }
        if (slot == Player && model) {
            const Byte *pc = &base.raw[base.byName[key] * Entry];
            if (blocks != (U16(pc + 6) ? U16(pc + 6) : U16(pc + 4))) {
                Reject(name, "PLAYER geometry sector length changed");
                continue;
            }
        }
        Map::const_iterator sector = virtualSectors.find(original);
        if (sector != virtualSectors.end() && !all)
            continue;
        source.resize(length);
        if (fseeko(image, (off_t)original * Sector, SEEK_SET) || fread(&source[0], 1, length, image) != length) {
            Reject(name, "short read");
            continue;
        }
        if (sector == virtualSectors.end()) {
            if (!Converted(&source[0], length, model, slot == Player)) {
                Reject(name, slot == Player && model ? "PLAYER needs three generic clumps and zero padding" :
                       Explain(&source[0], length, model));
                continue;
            }
            unsigned baseSector = U32(&base.raw[base.byName[key] * Entry]);
            bool overridden = false;
            for (Sectors::const_iterator it = mount.assets.begin(); it != mount.assets.end(); ++it)
                if (it->second.original == baseSector && !it->second.packedSector)
                    overridden = true;
            if (overridden)
                ++skipped;
            else if (slot == Player && blocks > maxPlayer)
                Reject(name, "PLAYER exceeds original streaming buffer");
            else
                Reject(name, "not mounted (check duplicate/overlap, DISABLE or original index)");
            continue;
        }
        const Asset &asset = mount.assets.find(sector->second)->second;
        if (asset.original != U32(&base.raw[base.byName[key] * Entry]) || asset.bytes != length ||
            (slot == Player && model && asset.original != sector->second)) {
            Reject(name, "incorrect unmodified PC slot or virtual size");
            continue;
        }
        size_t remain = (size_t)asset.sectors * Sector;
        actual.resize(remain);
        off_t offset = -1;
        ReadAsset(slot, sector->second, &actual[0], remain, offset);
        if (remain)
            Reject(name, "production reader fell back to the original");
        else if (memcmp(&actual[0], &source[0], length) ||
                 std::find_if(actual.begin() + length, actual.end(), std::bind2nd(std::not_equal_to<Byte>(), 0)) != actual.end())
            Reject(name, "content or padding mismatch");
        else {
            ++compared;
            comparedBytes += length;
        }
    }
    printf("%s: entries=%u mounted=%u compared=%u superseded=%u rejected=%u\n", imageNames[slot], count,
           (unsigned)virtualSectors.size(), compared - prior, skipped, failed - before);
}

void CheckExternal(const String &path, const String &prefix, unsigned depth)
{
    if (depth > 8)
        return;
    Names names = Children(path, MaxFiles);
    for (size_t i = 0; i < names.size(); ++i) {
        String actual = path + "/" + names[i];
        String key = prefix + Lower(names[i]);
        struct stat st;
        if (!Inspect(actual, st))
            continue;
        if (S_ISDIR(st.st_mode)) {
            bool internal = false;
            for (int k = 0; k < ImageCount; ++k)
                if (!depth && Lower(names[i]) == imageNames[k])
                    internal = true;
            if (!internal)
                CheckExternal(actual, key + "/", depth + 1);
        } else if (key.size() >= 4 && key.substr(key.size() - 4) == ".txd") {
            if (!Override(key.c_str())) {
                if (!Inspect(ResolvePath(key.c_str()), st))
                    Reject(key, "external PC file not present");
                else
                    Reject(key, "external dictionary not compatible");
            }
        }
    }
}
} // namespace

int main(int argc, char **argv)
{
    if (argc != 4 || chdir(argv[1]) != 0)
        return 2;
    auditUser = argv[2];
    all = !strcmp(argv[3], "--all");
    SierraMods::Init(2);
    int txd = EditionTextures(), dff = EditionModels();
    SierraMods::Init(2);
    if (EditionTextures() != txd || EditionModels() != dff)
        Reject("cache", "counts changed on warm restart");
    printf("profiles: active=%d available=%d blocked=%d lighting=%d partial=%d TXD=%d DFF=%d\n",
           EditionActive(), EditionAvailable(), Blocked(), EditionLightingActive(), EditionPartial(), txd, dff);
    for (int i = 0; i < ImageCount; ++i) {
        String path = ResolvePath((String("editions/ps2/models/") + imageNames[i] + ".img").c_str());
        FILE *file = fopen(path.c_str(), "rb");
        if (!file)
            continue;
        CheckPack(i, path, file);
        fclose(file);
    }
    CheckExternal(ResolvePath("editions/ps2/models"), "models/", 0);
    printf("total: compared=%u bytes=%llu rejected=%u\n", compared, comparedBytes, failed);
    return failed ? 1 : 0;
}

