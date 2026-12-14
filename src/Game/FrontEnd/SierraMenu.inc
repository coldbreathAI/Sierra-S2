#include "../Core/SierraFixes.h"
#include "../Core/SierraOptions.h"
#include "../../../port/linux/platform/SierraMods.h"

// Native front end. Strings here use the same one-byte alphabet as the PC GXT.
namespace {
const int kPerPage = 5;
int modPage = 0;
bool vehicleGuide = false;
int failedScreen = -1;
int failedOption = -1;
int ModPages() { return (SierraMods::Count() + kPerPage - 1) / kPerPage; }
int ModIndex(int row)
{
    if (ModPages() > 1 && row == 0) return -1;
    return modPage * kPerPage + row - (ModPages() > 1 ? 1 : 0);
}
bool SierraScreen(int n) { return n >= SCR_SIERRA && n <= SCR_SIERRA_INPUT; }

void PrepareModPage()
{
    sMenuEntry *rows = aScreens[SCR_SIERRA_MODS].m_aEntries;
    memset(rows, 0, sizeof(aScreens[SCR_SIERRA_MODS].m_aEntries));
    const sMenuEntry page = {MENUOPT_SIERRA, "SZPAGE", TI_OPTION, 0, 0, 56, 97, {MENU_ALIGN_LEFT, 0}};
    const sMenuEntry pack = {MENUOPT_SIERRA, "SZPACK", TI_OPTION, 0, 0, 56, 0, {MENU_ALIGN_LEFT, 0}};
    const sMenuEntry reset = {MENUOPT_SIERRA, "SZOFF", TI_ENTER, 0, 0, 56, 0, {MENU_ALIGN_LEFT, 0}};
    const sMenuEntry back = {MENUOPT_BACK, "FEDS_TB", TI_ENTER, 0, 0, 320, 322, {MENU_ALIGN_CENTRE, 0}};
    const sMenuEntry how = {MENUOPT_JUMP, "SZHOW", TI_ENTER, SCR_SIERRA_INSTALL, 0, 56, 0, {MENU_ALIGN_LEFT, 0}};
    int row = 0;
    if (ModPages() > 1) rows[row++] = page;
    const int first = modPage * kPerPage;
    for (int i = first; i < first + kPerPage && i < SierraMods::Count(); ++i) {
        rows[row] = pack;
        rows[row].m_nY = 97 + row * 27 + (ModPages() == 1 ? 20 : 0);
        ++row;
    }
    if (row) {
        rows[row] = reset;
        rows[row].m_nY = 97 + row * 27 + (ModPages() == 1 ? 20 : 0);
        ++row;
    }
    if (row) {
        aScreens[SCR_SIERRA_INSTALL].m_nParentOption = row;
        rows[row] = how;
        rows[row].m_nY = 97 + row * 27 + (ModPages() == 1 ? 20 : 0);
        ++row;
    }
    rows[row] = back;
}

char *SierraLabel(const char *key, bool es, int row = -1)
{
    struct Label { const char *key, *es, *en; };
    static const Label labels[] = {
        {"SZROOT", "Sierra", "Sierra"}, {"SZPROF", "Estilo visual", "Visual style"},
        {"SZLENS", "Filtro de PS2", "PS2 filter"}, {"SZFIX", "Correcciones", "Game fixes"}, {"SZMOD", "Mods y texturas", "Mods and textures"},
        {"SZFHEAD", "SilentPatch", "SilentPatch"}, {"SZPAD", "Controles PS2", "PS2 controls"},
        {"SZSCENE", "Ver controles", "Show controls"}, {"SZHOW", "Instalar mods", "Install mods"},
        {"SZMHEAD", "Mis mods", "My mods"}, {"SZINTRO", "V\242deos de inicio", "Intro movies"},
        {"SZTITLE", "T\242tulo de misi\246n", "Mission title timing"},
        {"SZRES", "Resultado de misi\246n", "Mission result timing"},
        {"SZHELP", "Avisos de ayuda", "Help on completion"},
        {"SZMAP", "Cursor del mapa", "Map cursor"},
        {"SZRESET", "Activar todas", "Enable all"},
        {"SZPAGE", "P\230gina", "Page"}, {"SZOFF", "Desactivar todos", "Disable all"}
    };
    if (key[0] == 'S' && key[1] == 'Z') {
        if (!strcmp(key, "SZPACK")) {
            static char name[40];
            const unsigned char *src = (const unsigned char *)SierraMods::Name(ModIndex(row));
            int n = 0;
            while (*src && n < 23) {
                unsigned char c = *src++;
                // Never let pack names invoke GXT formatting or controller tokens.
                if (c >= 128 && c < 192) continue;
                if (c == 195 && *src >= 128 && *src < 192) {
                    const unsigned char latin[] = {161,169,173,179,186,177,129,137,141,147,154,145,188,156};
                    const unsigned char gxt[] = {152,158,162,166,170,174,129,135,139,143,147,173,172,149};
                    unsigned char value = *src++;
                    name[n++] = '?';
                    for (unsigned j = 0; j < sizeof(latin); ++j)
                        if (latin[j] == value) name[n-1] = (char)gxt[j];
                    continue;
                }
                name[n++] = c >= 32 && c < 126 ? (c == '_' ? ' ' : c) : '?';
            }
            if (*src) { name[n++] = '.'; name[n++] = '.'; name[n++] = '.'; }
            name[n] = 0;
            return name;
        }
        for (unsigned i = 0; i < sizeof(labels) / sizeof(labels[0]); ++i)
            if (!strcmp(key, labels[i].key)) return (char *)(es ? labels[i].es : labels[i].en);
    }
    return TheText.Get((char *)key);
}

char *SierraValue(int screen, int row, bool es)
{
    static char buf[40];
    bool enabled;
    if (screen == SCR_SIERRA_INSTALL) return NULL;
    if (screen == SCR_SIERRA_INPUT)
        return row != 0 ? NULL : (char *)(vehicleGuide ? (es ? "En coche" : "In a car") : (es ? "A pie" : "On foot"));
    if (screen == SCR_SIERRA) {
        if (row == 0) {
            static const char *profiles[] = {"PC", "Sierra", "PS2"};
            if (SierraOptions::Profile() == 2 && SierraMods::EditionAvailable() && !SierraMods::Blocked())
                return (char *)"PS2 HD";
            return (char *)profiles[SierraOptions::Profile()];
        }
        if (row == 1) {
            int on = 0;
            for (int i = 0; i < SierraFixes::Count; ++i) on += SierraFixes::Enabled(i);
            if (on == SierraFixes::Count) return (char *)(es ? "Todas activas" : "All on");
            if (!on) return (char *)(es ? "Desactivadas" : "All off");
            return (char *)(es ? "Personalizado" : "Custom");
        }
        if (row == 2) {
            if (SierraMods::Blocked()) return (char *)(es ? "En pausa" : "Bypassed");
            int on = 0;
            for (int i = 0; i < SierraMods::Count(); ++i) on += SierraMods::Enabled(i);
            if (!SierraMods::Count()) return (char *)(es ? "Sin mods" : "None installed");
            if (SierraMods::Pending()) return (char *)(es ? "Reiniciar" : "Restart");
            if (on) snprintf(buf, sizeof(buf), es ? (on == 1 ? "%d activo" : "%d activos") : "%d active", on);
            else snprintf(buf, sizeof(buf), es ? (SierraMods::Count() == 1 ? "%d instalado" : "%d instalados") :
                          "%d installed", SierraMods::Count());
            return buf;
        }
        if (row == 4) return (char *)(SierraOptions::Sharp() ? (es ? "N\242tido" : "Sharp") : (es ? "Cl\230sico" : "Classic"));
        if (row != 3) return NULL;
        enabled = SierraOptions::Intro();
    } else if (screen == SCR_SIERRA_FIXES) {
        if (row >= SierraFixes::Count) return NULL;
        enabled = SierraFixes::Enabled(row);
    } else {
        const int index = ModIndex(row);
        if (index < 0) {
            snprintf(buf, sizeof(buf), "%d / %d", modPage + 1, ModPages());
            return buf;
        }
        if (index >= SierraMods::Count() || index >= (modPage + 1) * kPerPage) return NULL;
        if (SierraMods::Blocked()) return (char *)(es ? "En pausa" : "Paused");
        if (SierraMods::Enabled(index) != SierraMods::Active(index))
            return (char *)(SierraMods::Enabled(index) ? (es ? "Se activar\230" : "Will enable") : (es ? "Se desactiva" : "Will disable"));
        return (char *)(SierraMods::Enabled(index) ? (es ? "Activo" : "On") : (es ? "Inactivo" : "Off"));
    }
    return (char *)(enabled ? (es ? "S\242" : "On") : (es ? "No" : "Off"));
}

void SierraAction(int screen, int row, int dir)
{
    bool ok = true;
    if (screen == SCR_SIERRA_INPUT) {
        if (!row) vehicleGuide = !vehicleGuide;
    } else if (screen == SCR_SIERRA) {
        if (row == 0) ok = SierraOptions::CycleProfile(dir);
        if (row == 3) ok = SierraOptions::ToggleIntro();
        if (row == 4) ok = SierraOptions::ToggleSharp();
    } else if (screen == SCR_SIERRA_FIXES) {
        ok = row == SierraFixes::Count ? SierraOptions::RestoreFixes() : SierraOptions::ToggleFix(row);
    } else {
        const int index = ModIndex(row);
        if (SierraMods::Blocked() && index >= 0) return;
        if (index < 0) {
            modPage = (modPage + (dir < 0 ? ModPages() - 1 : 1)) % ModPages();
            PrepareModPage();
        } else if (index >= SierraMods::Count() || index >= (modPage + 1) * kPerPage)
            ok = SierraMods::DisableAll();
        else
            ok = SierraMods::Toggle(index);
    }
    failedScreen = ok ? -1 : screen;
    failedOption = row;
}


const char *SierraHelp(int screen, int row, bool es, bool second)
{
    if (failedScreen == screen && failedOption == row)
        return second ? (es ? "Comprueba el espacio de la tarjeta SD." : "Check the free space on the SD card.")
                      : (es ? "No se pudo guardar el cambio." : "Could not save this change.");
    if (screen == SCR_SIERRA_INPUT) {
        if (second) return es ? "En los men\252s, A acepta y B vuelve atr\230s." : "In menus, A confirms and B goes back.";
        return es ? "Usa izquierda o derecha para ver los dos esquemas." : "Use left or right to switch layouts.";
    }
    if (screen == SCR_SIERRA_INSTALL) {
        if (second) return es ? "Descomprime el ZIP. Usa TXD, DFF o datos de PC." : "Unzip first. Use PC TXD, DFF or data files.";
        return es ? "Busca m\230s ejemplos en mods/README.txt." : "See mods/README.txt for examples.";
    }
    if (screen == SCR_SIERRA_MODS) {
        if (SierraMods::Blocked() && !SierraMods::Count())
            return second ? "switch/SierraSA/mods/DISABLE" : (es ? "Mods en pausa. Retira este archivo y reinicia el juego." : "Mods bypassed. Remove this file and restart the game.");
        if (!SierraMods::Count())
            return second ? (es ? "Consulta los ejemplos en mods/README.txt." : "See mods/README.txt for examples.")
                          : (es ? "A\252n no hay mods compatibles en la tarjeta SD." : "No compatible mods found on the SD card.");
        if (second) {
            if (SierraMods::Blocked()) return es ? "Para aplicar la lista, retira mods/DISABLE y reinicia." : "Remove mods/DISABLE and restart to apply this list.";
            if (SierraMods::Pending()) return es ? "Cambios pendientes. Cierra y abre el juego para aplicarlos." : "Changes pending. Restart the game to apply them.";
            if (SierraMods::AtLimit()) return es ? "L\242mite alcanzado. Revisa las carpetas de mods." : "Scan limit reached. Check the mods folder.";
            return es ? "Pulsa A para elegir. Reinicia para aplicar los cambios." : "Press A to select. Restart to apply changes.";
        }
        const int action = aScreens[SCR_SIERRA_MODS].m_aEntries[row].m_nAction;
        if (action == MENUOPT_BACK) return es ? "Volver al men\252 Sierra." : "Return to the Sierra menu.";
        if (action == MENUOPT_JUMP) return es ? "Abre la gu\242a para instalar un mod desde la SD." : "See how to install mods from your SD card.";
        int i = ModIndex(row);
        if (i < 0) return es ? "Usa izquierda o derecha para cambiar de p\230gina." : "Use left or right to turn the page.";
        if (i >= SierraMods::Count() || i >= (modPage + 1) * kPerPage)
            return es ? "Conserva todos los archivos de los paquetes." : "All pack files will be kept.";
        static char info[110];
        const int count = SierraMods::Files(i);
        const char *unit = es ? (count == 1 ? "archivo" : "archivos") : (count == 1 ? "file" : "files");
        const unsigned k = SierraMods::Kinds(i);
        const char *kind = k == SierraMods::Textures ? (es ? "Texturas" : "Textures") :
            k == SierraMods::Models ? (es ? "Modelos" : "Models") :
            k == SierraMods::Lighting ? (es ? "Luz y clima" : "Light and weather") :
            k == SierraMods::Data ? (es ? "Datos del juego" : "Game data") :
            (es ? "Varios tipos" : "Mixed pack");
        const char *state = SierraMods::Active(i) ? (es ? "En uso" : "In use") : (es ? "Sin usar" : "Not in use");
        snprintf(info, sizeof(info), "%s   /   %d %s   /   %s", kind, count, unit, state);
        return info;
    }
    if (screen == SCR_SIERRA_FIXES) {
        if (second) return es ? "Los cambios se aplican al instante." : "Changes take effect immediately.";
        static const char *hints[][2] = {
            {"El t\242tulo de misi\246n dura lo mismo en todas las resoluciones.", "Keep mission title timing consistent at all resolutions."},
            {"Ajusta el tiempo del resultado a la duraci\246n original.", "Restore original mission result timing."},
            {"Mantiene la ayuda visible al terminar una misi\246n.", "Keep help messages visible at the end of a mission."},
            {"Ajusta el grosor y los l\242mites del cursor a la pantalla.", "Scale the cursor and keep it within the map."},
            {"Activa las cuatro correcciones de esta pantalla.", "Enable all four fixes on this screen."},
            {"Vuelve al men\252 Sierra.", "Return to the Sierra menu."}
        };
        return hints[row][es ? 0 : 1];
    }
    if (row == 0) {
        if (second) {
            if (SierraOptions::PendingProfile())
                return es ? "Cierra y abre el juego para cambiar de edici\246n." : "Restart the game to change edition.";
            if (SierraMods::Blocked()) return es ? "Paquetes en pausa por mods/DISABLE." : "Packs bypassed by mods/DISABLE.";
            if (SierraMods::EditionActive()) {
                if (!SierraMods::EditionLightingActive())
                    return es ? "La iluminaci\246n de PS2 no est\230 activa." : "PS2 lighting is not active.";
                return es ? "Iluminaci\246n de PS2. Los recursos ausentes se leen de PC." : "PS2 lighting. Missing assets are taken from PC.";
            }
            return es ? "Usa izquierda o derecha para cambiar el estilo." : "Use left or right to switch styles.";
        }
        if (SierraOptions::Profile() == 2 && SierraMods::EditionAvailable() && !SierraMods::Blocked()) {
            static char edition[96];
            snprintf(edition, sizeof(edition), es ? "PS2 HD   /   %d modelos   /   %d diccionarios TXD" :
                "PS2 HD   /   %d models   /   %d TXD dictionaries", SierraMods::EditionModels(), SierraMods::EditionTextures());
            return edition;
        }
        static const char *presets[][2] = {
            {"PC   /   Colores de la versi\246n de ordenador.", "PC   /   Original PC colours."},
            {"Sierra   /   Luz c\230lida y contraste suave.", "Sierra   /   Warm light and soft contrast."},
            {"PS2   /   Filtro de color sobre recursos de PC.", "PS2   /   Colour filter on PC assets."}
        };
        return presets[SierraOptions::Profile()][es ? 0 : 1];
    }
    if (second && SierraOptions::PendingProfile())
        return es ? "Cierra y abre el juego para cambiar de edici\246n." : "Restart the game to change edition.";
    if (row == 4) {
        if (second) return es ? "Solo se aplica al estilo visual PS2." : "Only applies to the PS2 style.";
        return SierraOptions::Sharp() ? (es ? "Conserva el tono \230mbar y alinea las dos capas de color." : "Align both colour layers and keep the amber tint.") : (es ? "Reproduce el efecto de suavizado de la consola." : "Recreate the soft console image.");
    }
    if (second) {
        if (row == 1) return es ? "Son ajustes incluidos en Sierra. Abre para ver cada uno." : "Built into Sierra. Open to review each fix.";
        if (SierraMods::Blocked()) return es ? "Mods en pausa por el archivo mods/DISABLE." : "Mods bypassed by mods/DISABLE.";
        if (SierraMods::Pending()) return es ? "Reinicia el juego para aplicar los mods." : "Restart the game to apply mods.";
        return NULL;
    }
    if (row == 1) return es ? "SilentPatch corrige los avisos y el cursor del mapa." : "SilentPatch fixes message timing and the map cursor.";
    if (row == 2) return es ? "Abre para instalar o activar mods de la comunidad." : "See how to install or enable community mods.";
    if (row == 5) return es ? "Consulta los botones predeterminados a pie y en coche." : "See the default buttons on foot and in a car.";
    if (row == 3) return es ? "Reproduce los v\242deos al abrir el juego." : "Play the intro movies when starting the game.";
    return es ? "Los cambios se guardan autom\230ticamente." : "Changes are saved automatically.";
}

void SierraDrawGuide(int screen, bool es, float sx, float sy)
{
    const bool controls = screen == SCR_SIERRA_INPUT;
    if (!controls && screen != SCR_SIERRA_INSTALL &&
        (screen != SCR_SIERRA_MODS || SierraMods::Count())) return;

    struct Tip { const char *key, *onFoot, *onFootEn, *car, *carEn; };
    static const Tip pad[] = {
        {"B", "Correr", "Sprint", "Acelerar", "Accelerate"},
        {"Y", "Saltar", "Jump", "Frenar y marcha atr\230s", "Brake and reverse"},
        {"X", "Entrar en un veh\242culo", "Enter vehicle", "Salir del veh\242culo", "Exit vehicle"},
        {"A", "Atacar", "Attack", "Acci\246n del veh\242culo", "Vehicle action"},
        {"L", "Centrar c\230mara o ver estad\242sticas", "Centre view or check stats", "Acci\246n secundaria", "Secondary action"},
        {"R", "Fijar objetivo", "Target lock", "Freno de mano", "Handbrake"},
        {"ZL / ZR", "Cambiar de arma", "Cycle weapons", "Mirar a los lados", "Look left or right"},
        {"L3 / R3", "Agacharse / mirar atr\230s", "Crouch / look back", "Claxon / misi\246n especial", "Horn / special mission"}
    };
    static const Tip steps[] = {
        {"1", "Cierra el juego y descomprime el mod en tu PC.", "Close the game and unzip your mod on a computer.", 0, 0},
        {"2", "Crea una carpeta para el mod en la SD.", "Create a folder for the mod on your SD card.", 0, 0},
        {"", "switch/SierraSA/mods/MiMod/", "switch/SierraSA/mods/MyMod/", 0, 0},
        {"3", "Copia dentro la carpeta models o data del mod.", "Copy the mod's models or data folder inside.", 0, 0},
        {"", "Ejemplo con una textura de coche", "Example car texture", 0, 0},
        {"", "MiMod/models/gta3/infernus.txd", "MyMod/models/gta3/infernus.txd", 0, 0},
        {"4", "Vuelve a este men\252 y activa el mod con A.", "Open this menu again and press A to enable it.", 0, 0},
        {"", "Cierra y abre el juego para aplicar el mod.", "Restart the game to apply the mod.", 0, 0}
    };
    CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
    CFont::SetEdge(1);
    CFont::SetOrientation(FO_LEFT);
    CFont::SetWrapx(598.0f * sx);
    const int count = controls ? sizeof(pad)/sizeof(pad[0]) : sizeof(steps)/sizeof(steps[0]);
    for (int i = 0; i < count; ++i) {
        const Tip &t = controls ? pad[i] : steps[i];
        const char *detail = controls && vehicleGuide ? (es ? t.car : t.carEn) : (es ? t.onFoot : t.onFootEn);
        float y = controls ? 138.0f + 21.3f*i : 108.0f + 23.0f*i + (i >= 3 ? 9 : 0) + (i >= 6 ? 9 : 0);
        if (t.key[0]) {
            CFont::SetScale(0.42f * sx, 0.83f * sy);
            CFont::SetColor(CRGBA(149,194,246,255));
            CFont::PrintString(57.0f*sx, y*sy, (char *)t.key);
        }
        CFont::SetColor(t.key[0] ? CRGBA(223,232,246,255) : CRGBA(149,180,216,255));
        const float x = controls ? 168.0f : 88.0f;
        CFont::SetScale(0.40f*sx, 0.78f*sy);
        const float w = CFont::GetStringWidth((char *)detail, true, false);
        if (w > (580.0f-x)*sx) CFont::SetScale(0.40f*sx*(580.0f-x)*sx/w, 0.78f*sy);
        CFont::PrintString(x*sx, y*sy, (char *)detail);
    }
    CFont::SetEdge(0);
}
}

