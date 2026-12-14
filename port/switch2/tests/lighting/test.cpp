// Isolated production table reader and post-filter coefficients, with a
// memory-backed file manager. All sample values in this file are synthetic.
#include "Core/TimeCycleSierra.h"
#include "Core/SierraVisual.h"
#include <assert.h>
#include <math.h>
#include <string.h>
#include <string>
#include <vector>

typedef unsigned char UInt8, uint8;
typedef signed char Int8;
typedef short Int16;
typedef int int32;
typedef FILE* s_native;
struct RwRGBA { uint8 red, green, blue, alpha; };
#define NUM_TIMECYCLE_HOURS 8
#define NUM_TIMECYCLE_WEATHERS 23
#define WEATHER_RAINY_COUNTRYSIDE 16
#define FILELOADER_LINE_LEN 512
#define PI 3.14159265
#define static_assert(condition, text) typedef char layout_check[(condition) ? 1 : -1]

static std::string source, warmth;
static bool edition;
static int opens, reads;
namespace CPostEffects {
bool m_bNightVision, m_bInfraredVision, m_bDarknessFilter, m_bCCTV;
}
static bool m_bExtraColourOn;
static int m_FogReduction;
static struct { float x, y, z; void Normalise() {} } m_vecDirnLightToSun;

namespace SierraMods { bool EditionLightingActive() { return edition; } }
namespace CFileMgr {
void SetDir(const char*) {}
FILE* OpenFile(const char* name, const char*)
{
    ++opens;
    std::string& data = !strcmp(name, "calidez.txt") ? warmth : source;
    return data.empty() ? NULL : fmemopen(&data[0], data.size(), "rb");
}
void CloseFile(FILE* f) { assert(!fclose(f)); }
int Read(FILE* f, char* dest, int n) { return fread(dest, 1, n, f); }
bool ReadLine(FILE* f, char* dest, int n) { return fgets(dest, n, f) != NULL; }
}
namespace CFileLoader {
char ms_line[FILELOADER_LINE_LEN];
char* LoadLine(s_native);
}
#include "lighting.inc"

using namespace SierraTimeCycle;
typedef CTimeCycle TC;

static bool Valid()
{
    FILE* f = CFileMgr::OpenFile("TIMECYC.DAT", "rb");
    if (!f) return false;
    bool ok = ValidateMod(f, source.size());
    CFileMgr::CloseFile(f);
    return ok;
}

static std::string Synthetic(int cols, int count = 184, int malformed = -1)
{
    std::string data = "\xef\xbb\xbf# Lighting\r\n\n\t// test\n";
    for (int row = 0; row < count; ++row) {
        if (row == malformed) data += "255 ";
        for (int col = row == malformed ? 3 : 0; col < cols; ++col) {
            char field[24];
            if (col == 51) data += row & 1 ? "0.5 " : "0 ";
            else {
                int value = (row * 7 + col * 13 + 19) % 256;
                if (col == 27) value = 900;
                if (col == 28) value = -72;
                if (col == 44) value = row == 0 ? 190 : 80;
                snprintf(field, sizeof(field), "%d%s", value, col % 3 ? "\t" : ", ");
                data += field;
            }
        }
        data += " // end\r\n";
    }
    return data;
}

static std::vector<uint8> RGB()
{
    std::vector<uint8> result;
    for (int b = 0; b < SierraBandCount; ++b)
        for (int w = 0; w < Weathers; ++w)
            for (int h = 0; h < Hours; ++h)
                result.push_back(s_bands[b].dest[h][w]);
    return result;
}

static void CheckTable(bool ps2)
{
    assert(Valid());
    edition = ps2;
    SierraVisual::SetProfile(ps2 ? 2 : 0);
    TC::Initialise(false);
    assert(LoadedPS2Table() == ps2);
    const std::vector<uint8> original = RGB();
    FILE* f = CFileMgr::OpenFile("TIMECYC.DAT", "rb");
    Sample previous = {};
    int high = 0;
    for (int row = 0; row < 184; ++row) {
        const int h = row % 8, w = row / 8;
        const char* line;
        do {
            line = FirstToken(CFileLoader::LoadLine(f));
            assert(line);
        } while (IsComment(line));
        Sample sample;
        assert(Decode(line, row == 134 ? &previous : NULL, sample));
        const float* v = sample.values;
        for (int b = 0; b < SierraBandCount; ++b)
            assert(s_bands[b].dest[h][w] == uint8(v[s_bands[b].index]));
        assert(TC::m_nAmbientRed[h][w] == uint8(v[0]) && TC::m_nAmbientGreen[h][w] == uint8(v[1]) &&
               TC::m_nAmbientBlue[h][w] == uint8(v[2]) && TC::m_nAmbientRed_Obj[h][w] == uint8(v[3]) &&
               TC::m_nAmbientGreen_Obj[h][w] == uint8(v[4]) && TC::m_nAmbientBlue_Obj[h][w] == uint8(v[5]));
        assert(TC::m_fFogStart[h][w] == short(v[28]) && TC::m_fFarClip[h][w] == short(v[27]));
        assert(TC::m_fWaterAlpha[h][w] == uint8(v[39]));
        assert(TC::m_nHighLightMinIntensity[h][w] == uint8(v[49]));
        assert(TC::m_nDirectionalMult[h][w] == uint8(v[51] * 100.0f));
        assert(TC::m_fPostFx1Alpha[h][w] == (int(v[40] * (ps2 ? 1 : 2)) & 255));
        assert(TC::m_fPostFx2Alpha[h][w] == (int(v[44] * (ps2 ? 1 : 2)) & 255));
        if (v[44] >= 128) ++high;
        previous = sample;
    }
    CFileMgr::CloseFile(f);
    const int before = opens;
    m_bExtraColourOn = true;
    m_FogReduction = 11;
    for (int i = 0; i < 50; ++i) {
        SierraVisual::SetProfile(1);
        SierraVisual::SetProfile(2);
        assert(RGB() == original && LoadedPS2Table() == ps2);
        SierraVisual::SetProfile(0);
        assert(RGB() == original && LoadedPS2Table() == ps2);
    }
    assert(before == opens && m_FogReduction == 11 && m_bExtraColourOn);
    printf("%s: 184 samples, %d second-layer alphas >= 128, 150 profile changes passed\n", ps2 ? "PS2" : "PC", high);
}

static void CheckScale()
{
    for (int i = 0; i < 256; ++i) {
        const FilterAlpha pc(StoreAlpha(i, false), false), ps2(StoreAlpha(i, true), true);
        assert(pc.pc == (2 * i & 255) && pc.console == (i & 127));
        assert(ps2.pc == (i < 128 ? 2 * i : 255) && ps2.console == (i < 128 ? i : 128));
        const RwRGBA a = {36, 97, 190, 210}, b = {64, 128, 205, ps2.pc};
        ConsoleBands bands;
        bands.Set(a, b, 1.0f, ps2.console);
        assert(bands.base[0] == 72 && bands.base[2] == 380);
        assert(bands.add[0] == ps2.console && bands.add[1] == ps2.console * 2);
    }
    const int times[] = {0, 5, 6, 7, 12, 19, 20, 22, 24};
    for (int i = 0; i < 9; ++i) assert(aTimeSamples[i] == times[i]);
    // Halfway between midnight and 05:00 the unclamped mean is 135.
    // Capping 190 at load time would incorrectly produce 104 at 02:30.
    int first = TC::m_fPostFx2Alpha[0][0], next = TC::m_fPostFx2Alpha[1][0];
    assert(first == 190 && next == 80 && FilterAlpha((first + next) / 2, true).console == 128);
}

static void CheckGrass()
{
    using namespace CPostEffects;
    for (int mode = 0; mode < 8; ++mode) {
        SierraVisual::SetProfile(mode < 2 ? mode : 2);
        m_bNightVision = mode == 3;
        m_bInfraredVision = mode == 4;
        m_bDarknessFilter = mode == 5;
        m_bCCTV = mode == 6;
        TC::m_ExtraColourInter = mode == 7 ? 0.25f : 0.0f;
        const bool ps2 = mode == 2;
        reads = 0;
        const SierraGrassLight light;
        for (int c = 0; c < 256; ++c) {
            const RwRGBA src = {uint8(c), uint8(c), uint8(c), 190};
            for (int i = 0; i < 256; ++i) {
                RwRGBA out = {0, 0, 0, uint8(i)};
                light.Apply(out, src, i);
                const int r = ps2 ? (c + 63 > 255 ? 255 : c + 63) : c;
                const int g = ps2 ? (c + 127 > 255 ? 255 : c + 127) : c;
                assert(out.red == r * i / 256 && out.green == g * i / 256);
                assert(out.blue == (ps2 ? 255 : c) * i / 256);
                assert(out.alpha == i && src.alpha == 190);
            }
        }
        assert(reads == (ps2 ? 3 : 0));
    }
    TC::m_ExtraColourInter = 0;
    puts("Vegetation: 524288 colour/intensity pairs, profile and mission guards passed");
}

int main(int argc, char** argv)
{
    if (argc > 1) {
        char buf[4096];
        while (size_t n = fread(buf, 1, sizeof(buf), stdin)) source.append(buf, n);
        assert(!ferror(stdin));
        CheckTable(!strcmp(argv[1], "ps2"));
        return 0;
    }
    source = Synthetic(51, 184, 134);
    CheckTable(false);
    assert(TC::m_nDirectionalMult[0][0] == 100);
    assert(TC::m_nAmbientRed[6][16] == TC::m_nAmbientRed[5][16]);
    source = Synthetic(52);
    CheckTable(false); // An ordinary mod with 52 columns retains PC semantics.
    assert(TC::m_fPostFx2Alpha[0][0] == 124);
    warmth = "100";
    CheckTable(true);
    CheckScale();
    CheckGrass();
    assert(TC::m_nDirectionalMult[0][0] == 0 && TC::m_nDirectionalMult[1][0] == 50);
    const std::vector<uint8> original = RGB();
    SierraVisual::SetProfile(1);
    assert(RGB() != original);
    SierraVisual::SetProfile(2);
    source = Synthetic(52, 183);
    edition = false;
    TC::Initialise(false);
    assert(!Valid() && LoadedPS2Table() && RGB() == original && m_bExtraColourOn && m_FogReduction == 11);
    source = Synthetic(52, 185); assert(!Valid());
    source = Synthetic(52, 184, 30); assert(!Valid());
    source = Synthetic(52, 184, 134); assert(Valid());
    source = Synthetic(53); assert(!Valid());
    source = Synthetic(52);
    source[1200] = '\0'; assert(!Valid());
    puts("Lighting tests passed");
}
