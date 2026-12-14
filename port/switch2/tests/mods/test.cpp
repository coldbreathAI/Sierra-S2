// Exercise the normal Win32 and asynchronous CD paths with synthetic assets.
// run.sh supplies a new, empty working directory and removes it afterwards.
#include "platform.h"
#include "SierraMods.h"
#include "IOP/cdstream/CdStream.h"
#include <windows.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utime.h>

#undef fopen
#undef chdir
#undef mkdir
#undef getcwd

// Minimal services normally supplied by the platform and renderer.
static std::string user;
const char *PortUserDirectory() { return user.c_str(); }
unsigned long long portRateCdWait, portRateCdBytes;
unsigned portRateCdReads;
bool portRateTrace;
unsigned long long PortNanoseconds() { return 0; }
void PortWaitNote(const char *, const void *) {}

namespace {
using namespace SierraMods;
using std::string;

string FirstBytes(const char *path, bool mod = true)
{
    FILE *f = mod ? gtasa_fopen(path, "rb") : fopen(path, "rb");
    assert(f);
    char buf[64];
    size_t n = fread(buf, 1, sizeof(buf), f);
    assert(!fclose(f));
    return string(buf, n);
}

void Write(const char *path, const string &s)
{
    FILE *f = fopen(path, "wb");
    assert(f);
    assert(fwrite(s.c_str(), 1, s.size(), f) == s.size());
    assert(!fclose(f));
}

struct Entry {
    uint32_t sector;
    uint16_t blocks, real;
    char name[24];
};

void Set32(string &s, size_t pos, uint32_t n) { memcpy(&s[pos], &n, 4); }

string Word(uint32_t value)
{
    string bytes(4, 0);
    Set32(bytes, 0, value);
    return bytes;
}

string Rw(unsigned type, const string &data)
{
    return Word(type) + Word((unsigned)data.size()) + Word(0x1803ffff) + data;
}

string Txd(unsigned bytes, char c, unsigned platform = 9)
{
    string raster(88, 0);
    Set32(raster, 0, platform);
    raster[8] = c;
    Set32(raster, 72, 0x500);
    Set32(raster, 76, 21);
    Set32(raster, 80, 0x10001); // 1 by 1
    Set32(raster, 84, 0x01040120);
    raster += Word(4) + string(4, c);
    string dict = Rw(0x16, Rw(1, Word(0x20001)) + Rw(0x15, Rw(1, raster) + Rw(3, "")) + Rw(3, ""));
    assert(bytes >= dict.size());
    dict.resize(bytes, 0);
    return dict;
}

string PcDxt(bool emptyBase)
{
    string raster(88, 0);
    Set32(raster, 0, 9);
    raster[8] = 'D';
    Set32(raster, 72, 0x8200);
    Set32(raster, 76, 0x31545844);
    Set32(raster, 80, 0x40004);
    Set32(raster, 84, 0x08040310);
    raster += emptyBase ? Word(0) : Word(8) + string(8, 'b');
    raster += Word(0) + Word(0); // 2x2 and 1x1 tail
    return Rw(0x16, Rw(1, Word(0x20001)) + Rw(0x15, Rw(1, raster) + Rw(3, "")) + Rw(3, ""));
}

string Dff(bool native = false, bool plugin = false, bool uv = false,
           const string &lights = "", unsigned count = 0, unsigned cameras = 0)
{
    const string empty = Rw(3, "");
    string frame = Word(1) + string(56, 0);
    Set32(frame, 52, 0xffffffffu);
    string frames = Rw(0xe, Rw(1, frame) + empty);
    string tri = Word(1) + Word(0x20000);
    string morph = string(16, 0) + Word(1) + Word(0) + string(36, 0);
    string mesh = Word(native ? 0x1000002 : 2) + Word(1) + Word(3) + Word(1) + tri + morph;
    string matList = Rw(8, Rw(1, Word(1) + Word(0xffffffffu)) + Rw(7, Rw(1, string(28, 0)) + empty));
    string geom = Rw(0xf, Rw(1, mesh) + matList + Rw(3, plugin ? Rw(0x510, "PS2") : ""));
    string atom = Rw(0x14, Rw(1, string(16, 0)) + empty);
    return (uv ? Rw(0x2b, Rw(1, Word(0))) : "") +
           Rw(0x10, Rw(1, Word(1) + Word(count) + Word(cameras)) + frames +
               Rw(0x1a, Rw(1, Word(1)) + geom) + atom + lights + empty);
}

string Archive()
{
    string image(7 * 2048, 0);
    image.replace(0, 4, "VER2");
    Set32(image, 4, 4);
    const Entry entries[] = {{1, 1, 0, "a.dff"}, {2, 1, 0, "one.txd"},
                             {3, 1, 0, "b.dff"}, {4, 3, 0, "two.txd"}};
    assert(sizeof(Entry) == 32);
    memcpy(&image[8], entries, sizeof(entries));
    image.replace(2048, 2048, string(2048, 'A'));
    image.replace(4096, 2048, string(2048, 'I'));
    image.replace(6144, 2048, string(2048, 'B'));
    image.replace(8192, 6144, string(6144, 'X'));
    return image;
}

// No game data. 23 weathers, eight times, optional 52nd multiplier.
string TimeCycle(const string &name, int cols, int rows = 184, int shortRow = -1)
{
    string data = "#" + name + "\r\n\t// test data\r\n\r\n";
    for (int i = 0; i < rows; ++i) {
        const bool rain = i == shortRow;
        if (rain) data += "255 ";
        for (int j = rain ? 3 : 0; j < cols; ++j) {
            data += j == 27 ? "900" : (j == 51 ? "0.5" : "64");
            data += j % 3 ? "\t" : ", ";
        }
        data += " // end\r\n";
    }
    return data;
}

void Setup()
{
    char cwd[4096];
    assert(getcwd(cwd, sizeof(cwd)));
    user = string(cwd) + "/user";
    const char *dirs[] = {"models", "data", "user", "user/data", "mods", "mods/AA", "mods/AA/Data",
                          "mods/AA/models", "mods/AA/models/gta3", "mods/Zpack", "mods/Zpack/data",
                          "mods/Invalid", "mods/Invalid/data", "mods/Invalid/models", "mods/Invalid/user"};
    for (size_t i = 0; i < sizeof(dirs) / sizeof(*dirs); ++i)
        assert(!mkdir(dirs[i], 0700));
    Write("data/timecyc.dat", "orig");
    Write("user/data/timecyc.dat", "user-data");
    Write("models/fonts.txd", Txd(192, 'F'));
    Write("mods/AA/Data/TIMECYC.DAT", TimeCycle("A1", 51, 184, 134));
    Write("mods/Zpack/data/timecyc.dat", TimeCycle("ZZ", 52));
    Write("mods/AA/models/fonts.txd", Txd(192, 'D'));
    Write("mods/AA/models/gta3/one.txd", Txd(6090, 'T'));
    Write("mods/AA/models/two.txd", Txd(256, 'S'));
    Write("mods/Invalid/data/GTASAsf1.b", "ignored");
    Write("mods/Invalid/user/timecyc.dat", "ignored");
    Write("mods/Invalid/data/GTA.DAT", "invalid-manifest");
    Write("mods/Invalid/data/abc.asi", "ignored");
    Write("mods/Invalid/models/fonts.txd", "fake file");
    assert(!symlink("../../AA/Data/TIMECYC.DAT", "mods/Invalid/data/timecyc.dat"));
    assert(!symlink("AA", "mods/InvalidSym"));
    Write("models/gta3.img", Archive());
    Write("models/gta_int.img", Archive());
}

void CheckOverlay()
{
    Init();
    assert(Count() == 2 && !strcmp(Name(0), "AA") && !strcmp(Name(1), "Zpack"));
    assert(Kinds(0) == (SierraMods::Lighting | SierraMods::Textures) && Kinds(1) == SierraMods::Lighting);
    assert(!Kinds(-1) && !Kinds(Count()) && !AtLimit());
    assert(Files(0) == 4 && Files(1) == 1 && !Files(-1) && !Name(2)[0]);
    assert(!Pending() && !Active(0) && !Enabled(0) && !Toggle(-1) && !Toggle(2) && !Blocked());
    assert(Toggle(0) && Pending() && Enabled(0) && !Active(0));
    assert(FirstBytes("data/timecyc.dat") == "orig");
    assert(Toggle(0) && !Pending() && Toggle(0));
    Init();
    assert(Active(0) && !Pending() && !Active(1));
    assert(FirstBytes("DATA\\tImeCYC.dAt") == TimeCycle("A1", 51, 184, 134).substr(0, 64));
    assert(FirstBytes("data/timecyc.dat", false) == "orig");
    assert(FirstBytes("models/fonts.txd")[60] == 'D');
    FILE *fp = gtasa_fopen("data/timecyc.dat", "r");
    char buf[64];
    assert(fp && fgets(buf, 64, fp) && !strcmp(buf, "#A1\n"));
    fclose(fp);
    assert(!chdir("data"));
    assert(FirstBytes("TiMeCyC.dat") == TimeCycle("A1", 51, 184, 134).substr(0, 64));
    assert(!chdir("../user"));
    assert(FirstBytes("data/timecyc.dat") == "user-data");
    assert(!Override("../data/timecyc.dat"));
    assert(!chdir(".."));
    fp = gtasa_fopen("data/timecyc.dat", "rb+");
    assert(fp && fgets(buf, 64, fp) && !strcmp(buf, "orig"));
    fclose(fp);
    HANDLE h = CreateFileA("data/timecyc.dat", GENERIC_READ, 0, NULL, OPEN_EXISTING, 0, NULL);
    DWORD got = 0;
    assert(ReadFile(h, buf, 2, &got, NULL) && got == 2 && !memcmp(buf, "#A", 2));
    assert(CloseHandle(h));
}

void CheckTimeCycle()
{
    const char *base = "data/timecyc.dat", *first = "mods/AA/Data/TIMECYC.DAT";
    const char *last = "mods/Zpack/data/timecyc.dat";
    const string a = TimeCycle("A1", 51, 184, 134), z = TimeCycle("ZZ", 52);
    assert(Toggle(1));
    Init();
    assert(FirstBytes(base) == z.substr(0, 64));
    string nul = z;
    nul[nul.size() - 10] = '\0';
    const string invalid[] = {
        "", "not a table", TimeCycle("missing", 51, 183), TimeCycle("extra", 51, 185),
        TimeCycle("too few", 50), TimeCycle("too many", 53), TimeCycle("wrong rain", 51, 184, 133),
        TimeCycle("bad last", 51, 183) + "1 2 3\n", nul, "#" + string(550, ' ') + "\n" + z
    };
    for (size_t i = 0; i < sizeof(invalid) / sizeof(*invalid); ++i) {
        Write(last, invalid[i]);
        Init();
        assert(Count() == 1 && Files(0) == 4 && Active(0));
        assert(FirstBytes(base) == a.substr(0, 64)); // earlier valid override
    }
    Write(first, "bad");
    Init();
    assert(!Override(base) && FirstBytes(base) == "orig"); // game data
    assert(Files(0) == 3 && FirstBytes("models/fonts.txd")[60] == 'D');
    const string bom = string("\xef\xbb\xbf") + TimeCycle("utf8", 52, 184, 134);
    Write(last, bom.substr(0, bom.size() - 2)); // valid even without final CRLF
    Init();
    assert(Count() == 2 && Active(1) && FirstBytes(base) == bom.substr(0, 64));
    Write(first, a);
    Write(last, z);
    assert(Toggle(1));
    Init();
    assert(Active(0) && !Active(1) && FirstBytes(base) == a.substr(0, 64));
    assert(FirstBytes(base, false) == "orig");
}

void CheckImage()
{
    FILE *fp = gtasa_fopen("models/GTA3.IMG", "rb");
    char tag[4];
    uint32_t count;
    assert(fp && fread(tag, 1, 4, fp) == 4 && !memcmp(tag, "VER2", 4));
    assert(fread(&count, 4, 1, fp) == 1 && count == 8);
    Entry table[8];
    assert(fread(table, sizeof(Entry), count, fp) == count && !fclose(fp));
    assert(table[0].sector == 1 && !table[1].name[0] && table[2].sector == 7 && table[2].blocks == 3);
    assert(!table[3].name[0] && table[4].sector == 3 && table[6].sector == 10);
    CdStreamInit(2);
    assert(CdStreamOpen("MODELS\\GTA3.IMG", false) == 0);
    assert(CdStreamOpen("models/gta_int.img", false) == 1 << 24);
    char out[6144], out2[6144];
    memset(out, '?', sizeof(out));
    memset(out2, '?', sizeof(out2));
    assert(CdStreamRead(0, out, 7, 3) && CdStreamRead(1, out2, 10, 3));
    assert(!CdStreamSync(0) && !CdStreamSync(1));
    assert(string(out, 6090) == Txd(6090, 'T') && out[6090] == 0 && out[6143] == 0);
    assert(string(out2, 256) == Txd(256, 'S') && out2[256] == 0 && out2[6143] == 0);
    assert(CdStreamRead(0, out, 1, 1) && CdStreamRead(1, out2, 3, 1));
    assert(!CdStreamSync(0) && !CdStreamSync(1));
    assert(out[0] == 'A' && out2[0] == 'B');
    // Simulate removing a mounted file and truncating another after boot.
    assert(!unlink("mods/AA/models/gta3/one.txd"));
    Write("mods/AA/models/two.txd", "truncated");
    assert(CdStreamRead(0, out, 7, 3) && CdStreamRead(1, out2, 10, 3));
    assert(!CdStreamSync(0) && !CdStreamSync(1));
    assert(out[0] == 'I' && out[2047] == 'I' && out[2048] == 0 && out[6143] == 0);
    assert(out2[0] == 'X' && out2[6143] == 'X');
    CdStreamRemoveImages();
    CdStreamShutdown();
    assert(FirstBytes("models/gta3.img", false) == Archive().substr(0, 64));
}

void CheckRecovery()
{
    assert(Toggle(1) && Pending() && !Active(1));
    Init();
    assert(Active(1) && FirstBytes("data/timecyc.dat") == TimeCycle("ZZ", 52).substr(0, 64));
    // Make it impossible to stage the next selection. Neither state should change.
    assert(!mkdir("user/SierraMods.cfg.new", 0700));
    Write("user/SierraMods.cfg.new/deny", "deny");
    assert(!Toggle(0) && Enabled(0));
    assert(!unlink("user/SierraMods.cfg.new/deny") && !rmdir("user/SierraMods.cfg.new"));
    // Simulate power loss both before and after the final rename.
    assert(!rename("user/SierraMods.cfg", "user/SierraMods.cfg.pending"));
    Init();
    assert(Active(0) && Active(1) && !Pending());
    Write("user/SierraMods.cfg.pending", "SierraMods 1\naa\n");
    Init();
    assert(Active(0) && Active(1) && !Pending());
    assert(!rename("user/SierraMods.cfg", "user/SierraMods.cfg.pending"));
    Write("user/SierraMods.cfg", "");
    Init();
    assert(Active(0) && Active(1) && !Pending());
    Write("user/SierraMods.cfg.pending", "");
    Init();
    assert(Active(0) && Active(1) && !Pending());
    Write("mods/DISABLE", "");
    Init();
    assert(Blocked() && Enabled(0) && !Active(0) && !Active(1) && !Pending());
    assert(FirstBytes("data/timecyc.dat") == "orig");
    assert(!unlink("mods/DISABLE"));
    Init();
    assert(Active(0) && Active(1));
    assert(DisableAll() && Pending() && Active(0) && !Enabled(0));
    Init();
    assert(!Active(0) && !Active(1) && !Pending());
    Write("user/SierraMods.cfg", "SierraMods 1\naa\ntruncated");
    Init();
    assert(!Enabled(0) && !Active(0) && !Pending());
    assert(Toggle(1));
    Init();
    assert(!Enabled(0) && Active(1));
}
// A partial VER2 image with the order and casing deliberately different
// from the four entries in the base image. No original data is copied.
string Pack(bool includeModel, char marker, bool large = false)
{
    string bytes((large ? 4096 : 3) * 2048, 0);
    bytes.replace(0, 4, "VER2");
    Set32(bytes, 4, includeModel ? 2 : 1);
    const Entry table[] = {{2, 1, 0, "One.TXD"}, {1, 1, 0, "A.DfF"}};
    memcpy(&bytes[8], table, sizeof(table));
    bytes.replace(4096, 2048, Txd(2048, marker));
    const string model = Dff(false, false, true);
    bytes.replace(2048, model.size(), model);
    return bytes;
}

Entry Find(const char *file, unsigned total, const char *name)
{
    FILE *f = gtasa_fopen(file, "rb");
    char tag[4];
    unsigned count;
    assert(f && fread(tag, 1, 4, f) == 4 && !memcmp(tag, "VER2", 4));
    assert(fread(&count, 4, 1, f) == 1 && count == total);
    Entry item;
    for (unsigned i = 0; i < count; ++i) {
        assert(fread(&item, sizeof(item), 1, f) == 1);
        if (!strcmp(item.name, name)) {
            fclose(f);
            return item;
        }
    }
    assert(false);
    return item;
}

void CheckLights(const char *loose)
{
    const string frame = Rw(1, Word(0));
    const string fields = Word(0x42480000) + string(16, 0); // radius 50
    const string point = fields + Word(0x00800003);
    const string soft = fields + Word(0x00820003);
    const string body = Rw(0x12, Rw(1, point) + Rw(3, ""));
    const string light = frame + body;
    const string good = Dff(false, false, true, light + frame + Rw(0x12, Rw(1, soft) + Rw(3, "")), 2);
    Write(loose, good);
    Init(2);
    assert(EditionModels() == 1);
    Entry item = Find("models/gta3.img", 6, "b.dff");
    assert(item.sector >= 7 && item.blocks == 1);
    CdStreamInit(1);
    assert(CdStreamOpen("models/gta3.img", false) == 0);
    char out[2048];
    assert(CdStreamRead(0, out, item.sector, 1) && !CdStreamSync(0));
    assert(string(out, good.size()) == good);
    // A changed frame reference at the same offset must fall back to PC.
    string corrupt = good;
    Set32(corrupt, corrupt.find(light) + 12, 1);
    Write(loose, corrupt);
    assert(CdStreamRead(0, out, item.sector, 1) && !CdStreamSync(0));
    assert(string(out, sizeof(out)) == string(2048, 'B'));
    CdStreamRemoveImages();
    CdStreamShutdown();

    const string bad[] = {
        corrupt, Dff(false, false, false, light, 2), Dff(false, false, false, light, 0),
        Dff(false, false, false, light, 1, 1), Dff(false, false, false, light, 0xffffffffu),
        Dff(false, false, false, Rw(1, Word(0) + Word(0)) + body, 1),
        Dff(false, false, false, frame + Rw(0x12, Rw(1, point + Word(0)) + Rw(3, "")), 1),
        Dff(false, false, false, frame + Rw(0x12, Rw(1, fields + Word(0x00830003)) + Rw(3, "")), 1),
        Dff(false, false, false, frame + Rw(0x12, Rw(1, fields + Word(0x00800103)) + Rw(3, "")), 1),
        Dff(false, false, false, frame + Rw(0x12, Rw(1, Word(0x7f800000) + point.substr(4)) + Rw(3, "")), 1),
        Dff(false, false, false, frame + Rw(0x12, Rw(1, point)), 1),
        Dff(false, false, false, frame + Rw(0x12, Rw(1, point) + Rw(3, Rw(0x510, "PS2"))), 1),
        Dff(false, false, false, light.substr(0, light.size() - 1), 1),
        Dff() + Dff() + Dff()
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(*bad); ++i) {
        Write(loose, bad[i]);
        Init(2);
        assert(!EditionModels() && EditionPartial());
    }
}

string PlayerPack(const string &model, unsigned blocks = 1)
{
    assert(model.size() <= blocks * 2048);
    string image((blocks + 1) * 2048, 0);
    image.replace(0, 4, "VER2");
    Set32(image, 4, 1);
    const Entry item = {1, (uint16_t)blocks, 0, "A.DfF"};
    memcpy(&image[8], &item, sizeof(item));
    image.replace(2048, model.size(), model);
    return image;
}

void CheckPlayer()
{
    const char *path = "Editions/PS2/MODELS/PLAYER.img";
    const char *base = "models/player.img";
    const string one = Dff(), three = one + one + one;
    Write(path, PlayerPack(three));
    Init(2);
    assert(EditionModels() == 1);
    Entry item = Find(base, 4, "a.dff");
    assert(item.sector == 1 && item.blocks == 1 && !item.real);
    assert(FirstBytes(base) == FirstBytes(base, false));
    CdStreamInit(1);
    assert(CdStreamOpen(base, false) == 0);
    char out[2048];
    assert(CdStreamRead(0, out, 1, 1) && !CdStreamSync(0));
    assert(string(out, three.size()) == three && !out[2047]);
    assert(CdStreamRead(0, out, 3, 1) && !CdStreamSync(0));
    assert(string(out, sizeof(out)) == string(2048, 'B'));
    CdStreamRemoveImages();
    CdStreamShutdown();

    const string bad[] = {
        PlayerPack(one), PlayerPack(one + one), PlayerPack(three + one),
        PlayerPack(three + "x"), PlayerPack(three, 2),
        PlayerPack(one + Dff(true) + one), PlayerPack(one + one + Dff(false, true)),
        PlayerPack(Dff(false, false, true) + one + one)
    };
    for (size_t i = 0; i < sizeof(bad) / sizeof(*bad); ++i) {
        Write(path, bad[i]);
        Init(2);
        assert(!EditionModels() && EditionPartial());
    }
    string alias = Archive();
    Set32(alias, 8 + 2 * sizeof(Entry), 1);
    Write(base, alias);
    Write(path, PlayerPack(three));
    Init(2);
    assert(!EditionModels() && EditionPartial());
    Write(base, Archive());
}

void CheckEdition()
{
    assert(DisableAll());
    Init(2);
    assert(!EditionAvailable() && !EditionActive() && !EditionPartial());
    const char *dirs[] = {"Editions", "Editions/PS2", "Editions/PS2/MODELS",
                          "Editions/PS2/MODELS/Gta3", "Editions/PS2/Data"};
    for (size_t i = 0; i < sizeof(dirs) / sizeof(*dirs); ++i)
        assert(!mkdir(dirs[i], 0700));
    const char *table = "Editions/PS2/Data/TimeCyc.dat";
    const char *mainImg = "Editions/PS2/MODELS/Gta3.IMG";
    const char *loose = "Editions/PS2/MODELS/Gta3/ONE.txd";
    const char *looseModel = "Editions/PS2/MODELS/Gta3/B.dff";
    Write(table, TimeCycle("short", 51, 183));
    Write("Editions/PS2/MODELS/FONTS.txd", Txd(256, 'E'));
    Write(loose, Txd(256, 'P', 0x00325350));
    Write(looseModel, Dff(true));
    Init(2);
    assert(EditionAvailable() && EditionPartial() && EditionActive());
    assert(!EditionLighting() && !EditionLightingActive() && EditionTextures() == 1 && !EditionModels());
    assert(!OpenDirectory("models/gta3.img"));
    Write(loose, PcDxt(false));
    Init(2);
    assert(EditionTextures() == 2);
    Write(loose, PcDxt(true));
    Init(2);
    assert(EditionTextures() == 1);
    Write(looseModel, Dff(false, true));
    string txd = Txd(256, 'P');
    Set32(txd, 52, 4);
    Write(loose, txd);
    Init(2);
    assert(!EditionModels() && EditionTextures() == 1);
    Write(looseModel, Dff(false, false, true).substr(0, 32));
    Set32(txd, 52, 9);
    Set32(txd, 52 + 88, 99999);
    Write(loose, txd);
    Init(2);
    assert(!EditionModels() && EditionTextures() == 1);

    Write("models/cutscene.img", Archive());
    Write("models/player.img", Archive());
    CheckLights(looseModel);
    CheckPlayer();
    Write(table, TimeCycle("PS2", 52));
    Write(mainImg, Pack(true, 'A', true));
    Write("Editions/PS2/MODELS/GTA_INT.IMG", Pack(true, 'I'));
    Write("Editions/PS2/MODELS/Cutscene.Img", Pack(true, 'C'));
    Write("Editions/PS2/MODELS/PLAYER.img", Pack(false, 'P'));
    Write(loose, Txd(256, 'L'));
    Write(looseModel, Dff());
    Init(1);
    assert(EditionAvailable() && !EditionActive() && !EditionPartial());
    assert(EditionTextures() == 5 && EditionModels() == 4 && EditionLighting() && !EditionLightingActive());
    assert(!Override("data/timecyc.dat") && !OpenDirectory("models/gta3.img"));
    assert(FirstBytes("models/fonts.txd")[60] == 'F');
    assert(Count() == 2);
    assert(!FirstBytes("user/Sierra-gta3.idx", false).empty());
    Init(2);
    assert(EditionActive() && !EditionPartial() && EditionLightingActive());
    assert(FirstBytes("DATA/TIMECYC.DAT") == TimeCycle("PS2", 52).substr(0, 64));
    assert(FirstBytes("models/fonts.txd")[60] == 'E');
    assert(Find("models/player.img", 4, "a.dff").sector == 1);
    const char *images[] = {"models/gta3.img", "models/gta_int.img", "models/cutscene.img", "models/player.img"};
    const char tags[] = {'L','I','C','P'};
    const unsigned counts[] = {10,8,8,4};
    CdStreamInit(2);
    for (int i = 0; i < 4; ++i) {
        assert(CdStreamOpen(images[i], false) == (i << 24));
        Entry item = Find(images[i], counts[i], "one.txd");
        assert(item.sector >= 7 && item.blocks == 1);
        char out[2048];
        assert(CdStreamRead(0, out, item.sector | (i << 24), 1) && !CdStreamSync(0));
        assert(out[60] == tags[i]);
        if (i != 3) {
            item = Find(images[i], counts[i], "a.dff");
            assert(CdStreamRead(1, out, item.sector | (i << 24), 1) && !CdStreamSync(1));
            const string model = Dff(false, false, true);
            assert(string(out, model.size()) == model);
        }
    }
    CdStreamRemoveImages();
    CdStreamShutdown();

    Write("mods/AA/models/gta3/one.txd", Txd(256, 'U'));
    assert(Toggle(0) && EditionLightingActive() && Pending());
    Init(2);
    assert(EditionActive() && EditionLighting() && !EditionLightingActive());
    assert(FirstBytes("models/fonts.txd")[60] == 'D');
    CdStreamInit(1);
    assert(CdStreamOpen(images[0], false) == 0);
    Entry item = Find(images[0], 10, "one.txd");
    char out[2048];
    assert(CdStreamRead(0, out, item.sector, 1) && !CdStreamSync(0) && out[60] == 'U');
    CdStreamRemoveImages();
    CdStreamShutdown();
    Write("mods/DISABLE", "");
    Init(2);
    assert(Blocked() && EditionAvailable() && !EditionActive() && !EditionLightingActive());
    assert(!OpenDirectory(images[0]) && !Override("data/timecyc.dat"));
    assert(DisableAll() && !unlink("mods/DISABLE"));
    Init(3);
    assert(!EditionActive() && EditionAvailable());
    assert(!unlink(loose));
    // Corrupt cache metadata. The pack must be reparsed rather than discarded.
    Write("user/Sierra-gta3.idx", "bad cache");
    Init(2);
    assert(!EditionPartial() && EditionModels() == 4 && EditionTextures() == 5);
    // A replacement may keep the same directory and timestamp. A cache or
    // compiled hint must never skip validation on the streaming thread.
    struct stat identity;
    assert(!stat(mainImg, &identity));
    const struct utimbuf times = {identity.st_atime, identity.st_mtime};
    string damaged = Pack(true, 'A', true);
    Set32(damaged, 4096 + 52, 4); // Native PS2, same number of sectors
    Write(mainImg, damaged);
    assert(!utime(mainImg, &times));
    Init(2);
    item = Find(images[0], 10, "one.txd");
    CdStreamInit(1);
    assert(CdStreamOpen(images[0], false) == 0);
    assert(CdStreamRead(0, out, item.sector, 1) && !CdStreamSync(0));
    assert(string(out, sizeof(out)) == string(2048, 'I'));
    CdStreamRemoveImages();
    CdStreamShutdown();

    // Duplicate sectors and nonzero realSize are rejected. The single
    // clump here is unsuitable for PLAYER, whose directory stays intact.
    string bad = Pack(true, 'B');
    Set32(bad, 8, 1);
    Write(mainImg, bad);
    Write("Editions/PS2/MODELS/PLAYER.img", Pack(true, 'P'));
    Init(2);
    assert(EditionPartial() && EditionModels() == 3 && EditionTextures() == 4);
    assert(Find("models/player.img", 4, "a.dff").sector == 1);
    bad = Pack(false, 'B');
    Set32(bad, 12, 0x00010001);
    Write(mainImg, bad);
    Init(2);
    assert(EditionPartial() && EditionTextures() == 4);
    assert(FirstBytes("models/gta3.img", false) == Archive().substr(0, 64));
}
} // namespace

int main()
{
    Setup();
    CheckOverlay();
    CheckTimeCycle();
    CheckImage();
    CheckRecovery();
    CheckEdition();
    Write("mods/AA/models/gta3/b.dff", Dff());
    Init();
    assert(!strcmp(Name(0), "AA") && (Kinds(0) & SierraMods::Models));
    puts("SierraMods integration passed");
    return 0;
}
