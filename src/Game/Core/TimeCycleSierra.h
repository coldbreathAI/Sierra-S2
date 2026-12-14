#pragma once

#include <stdlib.h>
#include <stdio.h>

// Table decoding and the post-filter alpha conversion share the same source convention.
namespace SierraTimeCycle
{
    static const int DefaultWarmth = 75;
    static const int SettingBytes = 32;
    static const int LineBytes = 512;
    static const int Hours = 8;
    static const int Weathers = 23;
    static const int RainyCountryside = 16;
    static const int RainyHour = 6;

    // Tied to the last successfully loaded table, not a menu selection.
    bool LoadedPS2Table();

    // Decode has already limited each alpha to 0..255. Preserve the PC
    // loader's truncation and low byte (255 * 2 -> 254), including for
    // PC mods that define a directional multiplier in the 52nd column.
    // Disc alphas are native GS units. Store all eight bits to let the
    // game interpolate them without wrapping or saturating at a keyframe.
    inline unsigned char StoreAlpha(float raw, bool ps2)
    {
        const unsigned value = (unsigned)(ps2 ? raw : raw * 2.0f);
        return (unsigned char)(value & 255U);
    }

    // Only convert the final interpolated value. The console filter uses
    // 128 as unity. The normal PC path, including vision and other scripted
    // effects, uses 255. See aap/SkyGfx, main.cpp and ColourFilter_switch.
    struct FilterAlpha
    {
        unsigned char pc;
        int console;

        FilterAlpha(unsigned char stored, bool ps2)
        {
            pc = ps2 ? (stored >= 128 ? 255 : stored * 2) : stored;
            console = ps2 ? (stored >= 128 ? 128 : stored) : stored / 2;
        }
    };

    inline bool Space(char c)
    {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n';
    }

    // A mod saved by a Windows editor can have a UTF-8 BOM, including
    // before a comment. Skip it consistently at mount time and game load.
    inline const char* FirstToken(const char* line)
    {
        if (!line)
            return NULL;
        if ((unsigned char)line[0] == 0xef && (unsigned char)line[1] == 0xbb && (unsigned char)line[2] == 0xbf)
            line += 3;
        while (Space(*line))
            ++line;
        return line;
    }

    inline bool IsComment(const char* line)
    {
        return !line[0] || line[0] == '/' || line[0] == '#';
    }

    // Optional calidez.txt in the game's root directory. A single decimal
    // integer from 0 to 100. Accept Windows line endings and a UTF-8 BOM.
    inline int ParseWarmth(const char* text, int length)
    {
        if (!text || length <= 0 || length >= SettingBytes)
            return DefaultWarmth;
        int i = 0;
        if (length >= 3 && (unsigned char)text[0] == 0xef &&
            (unsigned char)text[1] == 0xbb && (unsigned char)text[2] == 0xbf)
            i = 3;
        while (i < length && Space(text[i]))
            ++i;
        const int first = i;
        int result = 0;
        while (i < length && text[i] >= '0' && text[i] <= '9')
        {
            result = 10 * result + (text[i++] - '0');
            if (result > 100)
                return DefaultWarmth;
        }
        if (first == i)
            return DefaultWarmth;
        while (i < length && Space(text[i]))
            ++i;
        return i == length ? result : DefaultWarmth;
    }

    struct Sample
    {
        float values[52];
    };

    // The usual PC row contains 51 values. Preserve a mod's explicit 52nd
    // value. Decode to a temporary row so an incomplete conversion never
    // inherits an earlier sample's trailing fields.
    inline bool Decode(const char* line, const Sample* rainyPrevious, Sample& result)
    {
        if (!line)
            return false;
        Sample sample = {};
        float* v = sample.values;
        unsigned n = 0;
        for (;;)
        {
            while (Space(*line))
                ++line;
            if (!*line || *line == '#' || (line[0] == '/' && line[1] == '/'))
                break;
            if (n == 52)
                return false;
            const char* number = line;
            if (*number == '+' || *number == '-')
                ++number;
            if (*number == '.')
                ++number;
            if (*number < '0' || *number > '9')
                return false;
            char* end = NULL;
            const float value = strtof(line, &end);
            if (end == line || (end[0] && !Space(end[0]) && end[0] != '#' &&
                !(end[0] == '/' && end[1] == '/')) || !(value >= -32768.0f && value <= 32767.0f))
                return false;
            v[n++] = value;
            line = end;
        }

        // SilentPatch (MIT, Silent). The stock 20:00 RAINY_COUNTRYSIDE
        // sample has a stray 255 instead of three ambient components. Only
        // repair this one malformed shape, using that weather's 19:00 sample.
        if (rainyPrevious && (n == 49 || n == 50) && v[0] == 255.0f)
        {
            for (unsigned j = n - 1; j > 0; --j)
                v[j + 2] = v[j];
            for (unsigned j = 0; j < 3; ++j)
                v[j] = rainyPrevious->values[j];
            n += 2;
        }
        if (n == 51)
            v[51] = 1.0f;
        else if (n != 52)
            return false;

        // The distances are signed shorts (fog can start below zero).
        // Sizes are signed bytes in tenths, ground light is an unsigned
        // byte in tenths. Keep even custom values within the storage range.
        for (unsigned j = 0; j < 51; ++j)
        {
            if (j == 27 || j == 28)
                continue;
            const float high = (j >= 21 && j <= 23) ? 12.7f : (j == 29 ? 25.5f : 255.0f);
            v[j] = v[j] < 0.0f ? 0.0f : (v[j] > high ? high : v[j]);
        }
        v[51] = v[51] < 0.0f ? 0.0f : (v[51] > 2.55f ? 2.55f : v[51]);
        result = sample;
        return true;
    }

    // Match CFileLoader::LoadLine's comma handling and bounded fgets
    // before letting a mod hide a working timecycle. No rows are published.
    inline bool ValidateMod(FILE* file, unsigned bytes)
    {
        char line[LineBytes];
        Sample previous = {};
        unsigned seen = 0;
        int row = 0;
        while (fgets(line, sizeof(line), file))
        {
            unsigned n = 0;
            while (line[n])
            {
                const unsigned char c = (unsigned char)line[n];
                if (c < 32 && !Space(line[n]))
                    return false;
                if (line[n] == ',')
                    line[n] = ' ';
                ++n;
            }
            seen += n;
            // Do not accept split lines or embedded zero bytes.
            if (!n || seen > bytes || (line[n - 1] != '\n' && seen != bytes))
                return false;
            const char* fields = FirstToken(line);
            if (IsComment(fields))
                continue;
            const bool rainy = row == RainyCountryside * Hours + RainyHour;
            Sample sample;
            if (row >= Hours * Weathers || !Decode(fields, rainy ? &previous : NULL, sample))
                return false;
            previous = sample;
            ++row;
        }
        return !ferror(file) && seen == bytes && row == Hours * Weathers;
    }

    // Only the five graded RGB triplets are cached after a successful load.
    // Surrender a channel if a script or a live mod has since replaced it.
    struct Channel
    {
        unsigned char pc, warm;
        bool owned;

        void Load(unsigned char& dest, float base, float tinted, bool sierra)
        {
            pc = (unsigned char)base;
            warm = (unsigned char)tinted;
            owned = pc != warm;
            dest = sierra ? warm : pc;
        }

        void Switch(unsigned char& dest, bool wasSierra)
        {
            if (!owned)
                return;
            if (dest != (wasSierra ? warm : pc))
                owned = false;
            else
                dest = wasSierra ? pc : warm;
        }
    };

    inline int Limit(int x)
    {
        return x < 0 ? 0 : (x > 1000 ? 1000 : x);
    }

    inline void Tint(float* rgb, int weight, int gain)
    {
        const int r = int(rgb[0]), g = int(rgb[1]), b = int(rgb[2]);
        const int y = (54 * r + 183 * g + 19 * b + 128) / 256;
        const int shadows = Limit((y - 12) * 1000 / 96);
        const int highlights = Limit((255 - y) * 1000 / 40);
        const int a = int(1LL * weight * gain * shadows * highlights / 1000000000);
        rgb[0] += ((255 - r) * a * 82 + 50000) / 100000;
        rgb[1] -= (g * a * 10 + 50000) / 100000;
        rgb[2] -= (b * a * 51 + 50000) / 100000;
    }

    inline void Grade(Sample& sample, unsigned weather, unsigned hour, int warmth)
    {
        // Time samples at 00, 05, 06, 07, 12, 19, 20 and 22. Leave rain,
        // fog, sandstorm, underwater and both extra/interior palettes intact.
        static const int times[] = {0, 0, 320, 580, 290, 1000, 690, 0};
        static const int outdoors[] = {
            1000, 950, 960, 900, 450, 700, 780, 350, 0, 0, 880, 930,
            450, 820, 850, 450, 0, 920, 840, 0, 0, 0, 0
        };
        if (weather >= 23 || hour >= 8 || warmth <= 0 || warmth > 100)
            return;
        const int w = (warmth * times[hour] * outdoors[weather] + 50000) / 100000;
        if (!w)
            return;
        // Sky top, horizon, solar corona and both post-effect RGB bands.
        // Leave alpha, ambient, directional light, water and UI untouched.
        Tint(sample.values + 9, w, 440);
        Tint(sample.values + 12, w, 690);
        Tint(sample.values + 18, w, 280);
        Tint(sample.values + 41, w, 240);
        Tint(sample.values + 45, w, 220);
    }
}
