// SFA-NX's - (minus) menu, drawn with Aurora's Dear ImGui draw lists in the style of the game's own menus
// (see "menu look" below). It opens on a list of pages; A enters one, B goes back to the list (and closes the
// menu from the list), L / R step to the previous / next page while one is open:
//   Gameplay: Autosave, Fast Climbing, Jump Off Wall, Rumble, Language.
//   Controls: Button Mapping, Invert Look, Free Camera (Off / Press R Stick / Always), Invert Free Camera X / Y,
//             L Stick Cycle (Map, Spells, Tricky, Items; only with Free Camera: Always), D-Pad Spells, Free Aim,
//             Aim Slowdown, Aim Sensitivity, Crosshair Colour, Freeze Blast Crosshair.
//   Display:  Show FPS, Docked Resolution, Widescreen HUD, HUD Edge Distance, Rumble Blur.
//   Mods:     HD Textures, then each code mod built into the NRO whose folder is in mods/: on/off (at next
//             start) and, while on, its toggle options, which apply at once (mod_host_switch.cpp sfaMods*).
//   System:   Shader Pack, Updates, Extra Logging.
//   The gameplay tweaks (Rumble Blur, the aim and crosshair rows, Fast Climbing, Jump Off Wall, Autosave) are off
//   by default, apply at once and are read by the game through sfaTweak*.
//   A first-start offer (draw_offer) asks to download the shader pack while none is installed.
//   Debug: (only with debug_menu=1 in switch_menu.ini, off by default) the profiler, thread placement (perf_switch.cpp policies, switched live), the audio thread
//          (port/src/ai_shim.c), frame overlap / frame step / pacing, the renderer, GPU clock and GPU
//          options, the shader tour and clearing the shader cache.
// Some settings apply at once; compression, Z-cull, BC1 textures and HD textures are read by the renderer
// at startup and show "(restart)" until then.
// Drawn at the end of every game frame (port/src/vi_shim.c, VIWaitForRetrace). While it is open the game sees
// no pad input (switch/src/input_trace_switch.c's PADRead wrapper calls sfaSwitchMenuFilterPad). Settings are
// kept in sdmc:/switch/SFA-NX/config/switch_menu.ini (the profiler always starts off).
//
// Button mapping: one Switch control per GameCube button (port 1). The defaults are whatever Aurora gives
// the controller (read when it connects); changes are written to Aurora's mapping table, and the ini only
// holds a "map=" line once something was changed. GameCube L/R keep their analog value when bound to ZL/ZR.
// SDL reports ZL/ZR as axes, which Aurora's button table cannot hold, so digital buttons bound to ZL/ZR are
// set in sfaSwitchMenuFilterPad. The page also lights each GameCube button and shows the sticks, triggers and
// raw Switch buttons live, to check every input.
#include <aurora/imgui.h>
#include <dolphin/pad.h>
#include <SDL3/SDL.h>
#include <algorithm>
#include <cfloat>
#include <cmath>  // std::fabs for the left stick menu navigation, std::pow / std::sqrt for the stick curve
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <switch.h>
#include "log_switch.h"  // the Extra Logging row (sfa_log_extra / sfa_log_set_extra)

extern "C" void sfaProfSetEnabled(int on);     // prof_switch.cpp
extern "C" int sfaProfEnabled(void);
extern "C" void sfaProfSections(double* avgMs, double* maxMs, unsigned long long* samples);
extern "C" int melee_nx_perf_affinity(void);                 // perf_switch.cpp
extern "C" const char* melee_nx_perf_affinity_name(int policy);
extern "C" void melee_nx_perf_set_affinity(int policy);
extern "C" int fhAIThreaded(void);                            // port/src/ai_shim.c
extern "C" void fhAISetThreaded(int on);
extern "C" void aurora_set_frame_overlap(bool value);          // extern/aurora/lib/aurora.cpp
extern "C" bool aurora_frame_overlap(void);
extern "C" void aurora_set_direct_renderer(bool on);          // switch/deko/direct.cpp
extern "C" bool aurora_direct_renderer(void);
extern "C" int sfaShaderTourStart(int first);                 // switch/src/shader_tour_switch.c
extern "C" void sfaShaderTourStop(void);
extern "C" int sfaShaderTourActive(void);
extern "C" void sfaShaderTourStatus(char* out, int size);
extern "C" void sfaShaderTourFrame(void);
extern "C" int sfaShaderTourHasPlayer(void);
extern "C" int sfaShaderTourResumeWarp(void);
extern "C" void sfaShaderTourSetResumeWarp(int warp);
extern "C" int sfaShaderTourRoute(void);
extern "C" void sfaShaderTourSetRoute(int route);
extern "C" int sfaShaderTourStartHere(int hops);
extern "C" int sfaShaderTourHereDone(void);
extern "C" void fhRequestQuit(void);                            // port/src/foxhollow_quit.c
// Renderer activity (as the shader tour reads it): work queued, and a running total through the pointer.
extern "C" int swdk_shader_activity(unsigned* compiled);         // switch/deko/shaders.cpp
extern "C" unsigned aurora_pipeline_activity(unsigned* created); // extern/aurora/lib/gfx/pipeline_cache.cpp
extern "C" int sfaDiscIsPal(void);                            // switch/src/main_sfa.cpp

namespace {

constexpr const char* kSettingsPath = "sdmc:/switch/SFA-NX/config/switch_menu.ini";

// Current settings. The sBoot* copies hold the values the running session started with, so the menu can
// show "(restart)" for settings that only apply at the next start.
bool sShowFps = false;
// Profiler shown small: one "PROF <samples>" tag next to the FPS counter instead of the big phase box (that
// box covers the health bar). The profiler itself runs the same either way (GPU timing, profile dumps).
bool sProfCompact = false;
bool sInvertLook = false;
// Rumble (switch_menu.ini rumble): off silences the controller's vibration. The game still decides when to
// rumble (its own option too); this only gates the Switch SDL driver through its SDL_SWITCH_RUMBLE hint
// (switch/patches/sdl-dusklight-sfa-nx-rumble.patch). Applies at once.
bool sRumble = true;
bool sLoaded;
// Handheld GPU clock 460 MHz (a retail profile) is on by default: at 307 MHz busy areas like Thorntail are
// GPU-bound at 40-48 fps.
bool sGpuBoost = true;
// Render compression (colour + depth) and Z-cull are on by default since v1.0.8: same picture, less GPU work.
int sCompression = 2;
bool sZcull = true;
bool sTexBc1 = true;  // BC1 textures: on by default since v1.0.8 (less texture bandwidth)
bool sHdTextures = true;
bool sBootHdTextures = true;
// Shader Pack (switch_menu.ini shader_pack, read at start by shaderdb_switch.cpp): use the shader database
// next to the player's own shaders. shader_offer 0: never show the first-start download offer.
bool sShaderPack = true;
bool sBootShaderPack = true;
bool sShaderOffer = true;
// Game text language as the game numbers it (0 English, 1 French, 2 German, 3 Italian, 5 Spanish; 4 is
// Japanese, which only the Japanese disc uses). main_sfa.cpp passes it to the game at start as
// FOXHOLLOW_LANGUAGE, only for the PAL disc, the one that has the other languages' text.
int sLanguage = 0;
int sBootLanguage = 0;
constexpr int kLanguages[] = {0, 1, 2, 3, 5};
// Each language under its own name, as language pickers usually show them.
constexpr const char* kLanguageNames[] = {"English", "Français", "Deutsch", "Italiano", "", "Español"};

// Menu text for the Game tab, the title and the button mapping page in the game's other languages (the Debug
// tab stays English: it is for testing). Keyed by the English text; tr() falls back to English for anything
// missing. Columns: French, German, Italian, Spanish. The default ImGui font covers Latin-1, so the accents
// render. Format strings keep their %s / %d in the same order.
struct Translation {
    const char* english;
    const char* other[4];
};
constexpr Translation kTranslations[] = {
    {"STAR FOX ADVENTURES OPTIONS", {"OPTIONS DE STAR FOX ADVENTURES", "STAR FOX ADVENTURES OPTIONEN",
                                     "OPZIONI DI STAR FOX ADVENTURES", "OPCIONES DE STAR FOX ADVENTURES"}},
    {"BUTTON MAPPING", {"CONFIGURATION DES BOUTONS", "TASTENBELEGUNG", "CONFIGURAZIONE TASTI",
                        "CONFIGURACIÓN DE BOTONES"}},
    {"Show FPS", {"Afficher les FPS", "FPS anzeigen", "Mostra FPS", "Mostrar FPS"}},
    {"Invert Look", {"Inverser la caméra", "Kamera invertieren", "Inverti visuale", "Invertir cámara"}},
    {"Rumble", {"Vibration", "Vibration", "Vibrazione", "Vibración"}},
    {"HD Textures", {"Textures HD", "HD-Texturen", "Texture HD", "Texturas HD"}},
    {"Docked Resolution", {"Résolution (TV)", "Auflösung (TV)", "Risoluzione (TV)", "Resolución (TV)"}},
    {"Widescreen HUD", {"HUD écran large", "Breitbild-HUD", "HUD widescreen", "HUD panorámico"}},
    {"Corrected", {"Corrigé", "Korrigiert", "Corretto", "Corregido"}},
    {"Stretched", {"Étiré", "Gestreckt", "Allungato", "Estirado"}},
    {"Language", {"Langue", "Sprache", "Lingua", "Idioma"}},
    {"Button Mapping", {"Configuration des boutons", "Tastenbelegung", "Configurazione tasti",
                        "Configuración de botones"}},
    {"Updates", {"Mises à jour", "Updates", "Aggiornamenti", "Actualizaciones"}},
    {"Shader Pack", {"Pack de shaders", "Shader-Paket", "Pacchetto shader", "Paquete de shaders"}},
    {"Not installed", {"Non installé", "Nicht installiert", "Non installato", "No instalado"}},
    {"New pack at next start", {"Nouveau pack au prochain lancement", "Neues Paket beim nächsten Start",
                                "Nuovo pacchetto al prossimo avvio", "Nuevo paquete al próximo inicio"}},
    {"SHADER PACK", {"PACK DE SHADERS", "SHADER-PAKET", "PACCHETTO SHADER", "PAQUETE DE SHADERS"}},
    {"No shader pack is installed. Without it the game pauses", {"Aucun pack de shaders. Sans lui, le jeu marque",
        "Kein Shader-Paket installiert. Ohne es stockt das Spiel", "Nessun pacchetto shader. Senza, il gioco si ferma",
        "No hay paquete de shaders. Sin él, el juego se detiene"}},
    {"briefly the first time it shows each new effect.", {"une pause la première fois qu'il montre un effet.",
        "kurz, wenn es einen Effekt zum ersten Mal zeigt.", "un attimo la prima volta che mostra un effetto.",
        "un momento la primera vez que muestra un efecto."}},
    {"Download it now (about 1 MB)?", {"Le télécharger maintenant (environ 1 Mo) ?",
        "Jetzt herunterladen (etwa 1 MB)?", "Scaricarlo ora (circa 1 MB)?", "¿Descargarlo ahora (aprox. 1 MB)?"}},
    {"Download", {"Télécharger", "Herunterladen", "Scarica", "Descargar"}},
    {"Not now", {"Plus tard", "Später", "Non ora", "Ahora no"}},
    {"Don't ask again", {"Ne plus demander", "Nicht mehr fragen", "Non chiedere più", "No volver a preguntar"}},
    {"Restart now", {"Redémarrer", "Jetzt neu starten", "Riavvia ora", "Reiniciar ahora"}},
    {"Later", {"Plus tard", "Später", "Più tardi", "Más tarde"}},
    {"Downloaded: used from the next start.", {"Téléchargé : utilisé au prochain lancement.",
        "Geladen: wird ab dem nächsten Start verwendet.", "Scaricato: usato dal prossimo avvio.",
        "Descargado: se usa desde el próximo inicio."}},
    {"No shader pack found online.", {"Aucun pack de shaders en ligne.", "Kein Shader-Paket online gefunden.",
        "Nessun pacchetto shader online.", "No se encontró ningún paquete en línea."}},
    {"(Later: - menu, Updates)", {"(Plus tard : menu -, Mises à jour)", "(Später: Menü -, Updates)",
        "(Più tardi: menu -, Aggiornamenti)", "(Más tarde: menú -, Actualizaciones)"}},
    {"Extra Logging", {"Journal détaillé", "Erweitertes Protokoll", "Log dettagliato", "Registro detallado"}},
    {"Close", {"Fermer", "Schließen", "Chiudi", "Cerrar"}},
    {"Restart", {"Redémarrer", "Neu starten", "Riavvia", "Reiniciar"}},
    {"Applies the changes", {"Applique les changements", "Übernimmt die Änderungen", "Applica le modifiche",
                             "Aplica los cambios"}},
    {"On", {"Oui", "An", "Sì", "Sí"}},
    {"Off", {"Non", "Aus", "No", "No"}},
    {"  (restart)", {"  (redémarrage)", "  (Neustart)", "  (riavvio)", "  (reinicio)"}},
    {"PAL disc only", {"Disque PAL uniquement", "Nur PAL-Disc", "Solo disco PAL", "Solo disco PAL"}},
    {"Custom", {"Personnalisé", "Eigene", "Personalizzata", "Personalizada"}},
    {"-Back", {"-Retour", "-Zurück", "-Indietro", "-Atrás"}},
    {"-Select", {"-Choisir", "-Auswählen", "-Seleziona", "-Seleccionar"}},
    {"-Remap", {"-Changer", "-Ändern", "-Cambia", "-Cambiar"}},
    // updater (Updates row)
    {"v%s  A: check", {"v%s  A : rechercher", "v%s  A: prüfen", "v%s  A: controlla", "v%s  A: buscar"}},
    {"Checking...", {"Recherche...", "Prüfe...", "Controllo...", "Buscando..."}},
    {"%s available  A: download", {"%s disponible  A : télécharger", "%s verfügbar  A: herunterladen",
                                   "%s disponibile  A: scarica", "%s disponible  A: descargar"}},
    {"Downloading %d%%", {"Téléchargement %d%%", "Download %d%%", "Download %d%%", "Descargando %d%%"}},
    {"%s downloaded  A: restart", {"%s téléchargé  A : redémarrer", "%s geladen  A: neu starten",
                                   "%s scaricato  A: riavvia", "%s descargado  A: reiniciar"}},
    {"Up to date (v%s)", {"À jour (v%s)", "Aktuell (v%s)", "Aggiornato (v%s)", "Actualizado (v%s)"}},
    {"No network", {"Pas de réseau", "Kein Netzwerk", "Nessuna rete", "Sin red"}},
    // button mapping page: rows, prompts and control names (GameCube and Switch share the D-Pad names)
    {"Reset To Defaults", {"Réinitialiser", "Standard wiederherstellen", "Ripristina predefiniti",
                           "Restablecer valores"}},
    {"Back", {"Retour", "Zurück", "Indietro", "Atrás"}},
    {"No controller on port 1", {"Aucune manette sur le port 1", "Kein Controller an Port 1",
                                 "Nessun controller sulla porta 1", "No hay mando en el puerto 1"}},
    {"Press a button... (- cancels)", {"Appuyez sur un bouton... (- annule)", "Taste drücken... (- bricht ab)",
                                       "Premi un tasto... (- annulla)", "Pulsa un botón... (- cancela)"}},
    {"Switch held: %s   (* = changed)", {"Switch appuyé : %s   (* = modifié)", "Switch gedrückt: %s   (* = geändert)",
                                         "Switch premuti: %s   (* = modificato)", "Switch pulsado: %s   (* = cambiado)"}},
    {"D-Pad Up", {"Croix haut", "Steuerkreuz oben", "Croce su", "Cruceta arriba"}},
    {"D-Pad Down", {"Croix bas", "Steuerkreuz unten", "Croce giù", "Cruceta abajo"}},
    {"D-Pad Left", {"Croix gauche", "Steuerkreuz links", "Croce sinistra", "Cruceta izquierda"}},
    {"D-Pad Right", {"Croix droite", "Steuerkreuz rechts", "Croce destra", "Cruceta derecha"}},
    {"Left stick press", {"Clic stick gauche", "Linken Stick drücken", "Pressione levetta sinistra",
                          "Pulsar stick izquierdo"}},
    {"Right stick press", {"Clic stick droit", "Rechten Stick drücken", "Pressione levetta destra",
                           "Pulsar stick derecho"}},
    {"(none)", {"(aucun)", "(keine)", "(nessuno)", "(ninguno)"}},
    // Mods tab gameplay tweaks and the Game tab's HUD edge distance.
    {"Rumble Blur", {"Flou de vibration", "Vibrationsunschärfe", "Sfocatura vibrazione", "Desenfoque de vibración"}},
    {"Free Aim", {"Visée libre", "Freies Zielen", "Mira libera", "Apuntado libre"}},
    {"Aim Slowdown (Hold R)", {"Visée ralentie (maintenir R)", "Zielverlangsamung (R halten)",
                              "Mira rallentata (tieni R)", "Apuntado lento (mantén R)"}},
    {"Aim Sensitivity", {"Sensibilité de visée", "Zielempfindlichkeit", "Sensibilità mira", "Sensibilidad de apuntado"}},
    {"Fast Climbing", {"Escalade rapide", "Schnelles Klettern", "Arrampicata veloce", "Escalada rápida"}},
    {"Jump Off Wall", {"Saut du mur", "Von der Wand springen", "Salto dal muro", "Saltar del muro"}},
    {"Autosave", {"Sauvegarde auto", "Automatisch speichern", "Salvataggio automatico", "Autoguardado"}},
    {"Crosshair Colour", {"Couleur du viseur", "Fadenkreuzfarbe", "Colore del mirino", "Color de la mira"}},
    {"Freeze Blast Crosshair", {"Viseur pour la glace", "Fadenkreuz für Eis", "Mirino per il ghiaccio",
                                "Mira para el hielo"}},
    {"White", {"Blanc", "Weiß", "Bianco", "Blanco"}},
    {"Red", {"Rouge", "Rot", "Rosso", "Rojo"}},
    {"Yellow", {"Jaune", "Gelb", "Giallo", "Amarillo"}},
    {"Green", {"Vert", "Grün", "Verde", "Verde"}},
    {"Cyan", {"Cyan", "Cyan", "Ciano", "Cian"}},
    {"Blue", {"Bleu", "Blau", "Blu", "Azul"}},
    {"Pink", {"Rose", "Pink", "Rosa", "Rosa"}},
    {"Black", {"Noir", "Schwarz", "Nero", "Negro"}},
    // D-Pad Spells panel: short spell names (switch_menu.cpp kSpellShort, by C-menu staff row)
    {"Fire", {"Feu", "Feuer", "Fuoco", "Fuego"}},
    {"Freeze", {"Glace", "Eis", "Gelo", "Hielo"}},
    {"Disguise", {"Déguiser", "Tarnung", "Travestimento", "Disfraz"}},
    {"Quake", {"Séisme", "Beben", "Sisma", "Sismo"}},
    {"Portal", {"Portail", "Portal", "Portale", "Portal"}},
    {"Stay", {"Reste", "Bleib", "Resta", "Quieto"}},
    {"Find", {"Cherche", "Such", "Cerca", "Busca"}},
    {"Flame", {"Flamme", "Flamme", "Fiamma", "Llama"}},
    {"Call", {"Appel", "Ruf", "Chiama", "Llamar"}},
    {"Boost", {"Propulsion", "Schub", "Spinta", "Impulso"}},
    {"Fast Run (Hold L)", {"Course rapide (maintenir L)", "Schnell laufen (L halten)", "Corsa veloce (tieni L)",
                           "Carrera rápida (mantén L)"}},
    {"Quick Turn (Tap L)", {"Demi-tour (appuyer sur L)", "Schnelle Wende (L tippen)", "Inversione (premi L)",
                            "Media vuelta (pulsa L)"}},
    {"Free Camera", {"Caméra libre", "Freie Kamera", "Telecamera libera", "Cámara libre"}},
    // Free Camera values, its inversion rows and the L Stick Cycle (Free Camera: Always)
    {"Press R Stick", {"Stick R", "R-Stick drücken", "Premi levetta R", "Pulsa stick R"}},
    {"Always", {"Toujours", "Immer", "Sempre", "Siempre"}},
    {"Invert Free Camera X", {"Inverser caméra libre X", "Freie Kamera X umkehren", "Inverti telecamera libera X",
                              "Invertir cámara libre X"}},
    {"Invert Free Camera Y", {"Inverser caméra libre Y", "Freie Kamera Y umkehren", "Inverti telecamera libera Y",
                              "Invertir cámara libre Y"}},
    {"L Stick Cycle: Map", {"Cycle stick L : carte", "L-Stick-Wechsel: Karte", "Ciclo levetta L: mappa",
                            "Ciclo stick L: mapa"}},
    {"L Stick Cycle: Spells", {"Cycle stick L : sorts", "L-Stick-Wechsel: Zauber", "Ciclo levetta L: magie",
                               "Ciclo stick L: hechizos"}},
    {"L Stick Cycle: Tricky", {"Cycle stick L : Tricky", "L-Stick-Wechsel: Tricky", "Ciclo levetta L: Tricky",
                               "Ciclo stick L: Tricky"}},
    {"L Stick Cycle: Items", {"Cycle stick L : objets", "L-Stick-Wechsel: Gegenstände", "Ciclo levetta L: oggetti",
                              "Ciclo stick L: objetos"}},
    {"Required", {"Obligatoire", "Immer dabei", "Obbligatorio", "Obligatorio"}},
    // L Stick Cycle: the name shown for a moment when the L Stick press changes what the D-Pad does
    {"D-Pad", {"Croix", "Steuerkreuz", "Croce", "Cruceta"}},
    {"Map", {"Carte", "Karte", "Mappa", "Mapa"}},
    {"Spells", {"Sorts", "Zauber", "Magie", "Hechizos"}},
    {"Items", {"Objets", "Gegenstände", "Oggetti", "Objetos"}},
    {"D-Pad Spells (Press L Stick)", {"Sorts sur la croix (stick L)", "Zauber aufs Steuerkreuz (L-Stick drücken)",
                                      "Magie sulla croce (premi levetta L)", "Hechizos en la cruceta (pulsa stick L)"}},
    // Page names (the menu's first list and the strip above an open page).
    {"Gameplay", {"Jouabilité", "Spielablauf", "Giocabilità", "Jugabilidad"}},
    {"Controls", {"Commandes", "Steuerung", "Controlli", "Controles"}},
    {"Display", {"Affichage", "Anzeige", "Schermo", "Pantalla"}},
    {"HUD", {"ATH", "HUD", "HUD", "HUD"}},
    {"Mods", {"Mods", "Mods", "Mod", "Mods"}},
    {"System", {"Système", "System", "Sistema", "Sistema"}},
    {"Minimap Opacity", {"Opacité de la mini-carte", "Minikarten-Deckkraft", "Opacità della minimappa",
                         "Opacidad del minimapa"}},
    {"HUD Edge Distance", {"Marge de l'ATH", "HUD-Randabstand", "Margine HUD", "Margen del HUD"}},
    {"Hide HUD", {"Masquer l'ATH", "HUD ausblenden", "Nascondi HUD", "Ocultar HUD"}},
    {"Left Stick Sensitivity", {"Sensibilité du stick gauche", "Empfindlichkeit linker Stick",
                                "Sensibilità levetta sinistra", "Sensibilidad del stick izquierdo"}},
    {"Right Stick Sensitivity", {"Sensibilité du stick droit", "Empfindlichkeit rechter Stick",
                                 "Sensibilità levetta destra", "Sensibilidad del stick derecho"}},
    {"Default", {"Par défaut", "Standard", "Predefinito", "Predeterminado"}},
    {"Reduced", {"Réduite", "Verringert", "Ridotto", "Reducido"}},
    {"Minimal", {"Minimale", "Minimal", "Minimo", "Mínimo"}},
    // Tab strip (upper case as drawn; DEBUG stays English like its tab).
    {"GAME", {"JEU", "SPIEL", "GIOCO", "JUEGO"}},
    {"MODS", {"MODS", "MODS", "MOD", "MODS"}},
    // Mods tab: mod names and option labels come from each mod's mod.json (English), so the built-in mods'
    // texts are listed here by that English text; another mod's text shows as its mod.json has it.
    {"Play As Krystal", {"Jouer avec Krystal", "Als Krystal spielen", "Gioca come Krystal", "Jugar como Krystal"}},
    {"Show Fox Backpack", {"Afficher le sac de Fox", "Fox' Rucksack zeigen", "Mostra lo zaino di Fox",
                           "Mostrar la mochila de Fox"}},
};

// Translates menu text into the language the game's text is in: the PAL disc's language as it was at start
// (the game only changes language at the next start, so the menu matches what the game shows), English on
// other discs. Returns the English text when there is no translation.
const char* tr(const char* english) {
    if (!sfaDiscIsPal()) {
        return english;
    }
    const int column = sBootLanguage == 5 ? 3 : sBootLanguage - 1;  // game numbers 1, 2, 3, 5 -> columns 0..3
    if (column < 0 || column > 3) {
        return english;
    }
    for (const Translation& t : kTranslations) {
        if (std::strcmp(t.english, english) == 0) {
            return t.other[column];
        }
    }
    return english;
}
int sHdTextureMb = 512;
int sBootCompression = 2;
bool sBootZcull = true;
bool sBootTexBc1 = true;

// Frame step: advance game time by whole 60 Hz frames (on) or by the measured frame time (off).
// Pacing: wait for the display's vsync (on, vsync_switch.cpp) or a CPU timer (off).
bool sWholeSteps = true;
bool sVsyncPace = true;

// Menu state: open, current tab and row, and last frame's button states (to detect new presses).
bool sOpen;
int sTab;
// The Debug tab is for testing builds: hidden unless switch_menu.ini has debug_menu=1 (never on by default,
// so released builds show only the Game tab). Its settings in the ini still apply when it is hidden.
bool sShowDebug;
int sSelected;
bool sPrevDown[SDL_GAMEPAD_BUTTON_COUNT];

// FPS counter: frames counted over half-second windows.
Uint64 sFpsStartNs;
int sFpsFrames;
float sFps;

// Every menu row; the tabs below list which rows each tab shows, in order.
enum Item {
    kItemFps,
    kItemInvertLook,
    kItemRumble,  // controller vibration on/off (apply_rumble); applies at once
    kItemProfiler,
    kItemThreads,
    kItemAudio,
    kItemOverlap,
    kItemFrameStep,
    kItemPacing,
    kItemRenderer,
    kItemGpuClock,
    kItemCompression,
    kItemZcull,
    kItemTexBc1,
    kItemHdTextures,
    kItemDockedRes,  // docked render size (switch/deko/device.cpp); applies at once
    kItemHudAspect,  // widescreen HUD: corrected or stretched (port/src/fh_hud_aspect.c); applies at once
    kItemLanguage,
    kItemMapping,
    kItemTour,
    kItemShaderCache,
    kItemShaderPack,  // use the shader database (shaderdb_switch.cpp); at next start
    kItemUpdate,
    kItemExtraLog,  // Extra logging (switch/src/log_switch.h): more detail in logs/log.txt for bug reports
    // Gameplay tweaks (Mods tab), off by default, read by the game code through the sfaTweak* functions:
    kItemRumbleBlur,      // motion blur while the controller rumbles (main/lightmap.c, main/pad.c)
    kItemFreeAim,         // staff aim: the stick moves the cursor, which stays put (no snapback; player.c)
    kItemAimSlowdown,     // staff aim: holding Z moves the cursor slower (player.c)
    kItemAimSensitivity,  // staff aim cursor speed, 10..200 % (player.c)
    kItemFastClimb,       // wall and ladder climbing 1.5x faster (player.c)
    kItemWallJump,        // A lets go of a climbing wall (player.c)
    kItemAutoSave,        // save at map loads and skip the pause menu's save prompt (dlls/engine/23, 0)
    kItemCrosshairColor,  // aim crosshair in one solid colour (dlls/engine/0 GameUI_hudDraw, intersect_render.c)
    kItemFreezeCrosshair, // aim crosshair also while Freeze Blast is selected (player.c playerStateAimStaff)
    kItemFastRun,         // hold L: run and swim faster (player.c playerStateMoving); value from kFastRunPercent
    kItemQuickTurn,       // tap L: Fox turns round, the camera swings behind him (player.c, camera DLL 66)
    kItemFreeCamera,      // right stick press: the right stick orbits the camera (camera DLL 66)
    kItemSpellPad,        // left stick press: staff spells on the D-Pad, shown where the minimap is (0.c)
    kItemFreeCamInvertX,  // free camera: stick left / right turns the other way
    kItemFreeCamInvertY,  // free camera: stick up / down moves the camera the other way
    kItemCycleMap,        // L Stick Cycle (Free Camera: Always): the D-Pad is the game's (the minimap's)
    kItemCycleSpells,     // L Stick Cycle: the D-Pad puts staff spells on Y (page 1, then page 2)
    kItemCycleTricky,     // L Stick Cycle: the D-Pad gives Tricky commands
    kItemCycleItems,      // L Stick Cycle: the D-Pad steers the C-menu like the C-Stick (always in the cycle)
    kItemHudEdge,         // widescreen HUD: how far the corner elements sit from the edges (fh_hud_aspect.c)
    kItemMinimapOpacity,  // the minimap's opacity, 0..100 % (dlls/engine/49 through sfaMinimapOpacity)
    kItemHideHud,         // hide the HUD: status bars, buttons, Tricky's icon, minimap (sfaHideHud)
    kItemLeftStickSens,   // left stick (GameCube main stick) response curve, 10..200 % (sfaSwitchMenuFilterPad)
    kItemRightStickSens,  // right stick (C-Stick and free camera) curve, 10..200 % (same, sfaFreeCamStick)
    kItemRestart,  // only listed while a changed setting waits for a restart (see tab_items)
    kItemClose,
    kItemCount
};

// The pages' rows, in order. kItemClose ends each page and is drawn "Back" there (it returns to the list).
// The Mods page is built in tab_items (HD Textures, then the code mods' rows).
constexpr int kGameplayItems[] = {kItemFastClimb, kItemWallJump, kItemFastRun, kItemQuickTurn,
                                  kItemRumble,    kItemRumbleBlur, kItemClose};
constexpr int kControlsItems[] = {kItemInvertLook,    kItemSpellPad,       kItemFreeAim,
                                  kItemAimSlowdown,   kItemAimSensitivity, kItemLeftStickSens,
                                  kItemRightStickSens, kItemClose};
constexpr int kDisplayItems[] = {kItemFps, kItemDockedRes, kItemClose};
// HUD page: everything about what the HUD shows and where (the widescreen HUD, minimap, crosshair).
constexpr int kHudItems[] = {kItemHudAspect,      kItemHudEdge,         kItemMinimapOpacity, kItemHideHud,
                             kItemCrosshairColor, kItemFreezeCrosshair, kItemClose};
// Free Camera page, in this order (not A-Z): the mode first, its inverts, then the L Stick Cycle rows, which are
// only listed with Free Camera: Always (tab_items).
constexpr int kFreeCamItems[] = {kItemFreeCamera,  kItemFreeCamInvertX, kItemFreeCamInvertY, kItemCycleMap,
                                 kItemCycleSpells, kItemCycleTricky,    kItemCycleItems,     kItemClose};
// System page: Button Mapping sits here with the other set-up rows (Language, Autosave, Shader Pack, Updates, logs).
constexpr int kSystemItems[] = {kItemLanguage, kItemAutoSave, kItemMapping, kItemShaderPack,
                                kItemUpdate,   kItemExtraLog, kItemClose};
constexpr int kDebugItems[] = {kItemProfiler,    kItemThreads, kItemAudio, kItemOverlap,     kItemFrameStep,
                               kItemPacing,      kItemRenderer, kItemGpuClock, kItemCompression, kItemZcull,
                               kItemTexBc1,      kItemTour,    kItemShaderCache, kItemClose};
// Page numbers (sTab); kTabHome is the list of pages the menu opens on. L / R step through the shown pages
// in this order (visible_tabs).
constexpr int kTabHome = -1;
constexpr int kTabGameplay = 0;
constexpr int kTabControls = 1;
constexpr int kTabDisplay = 2;
constexpr int kTabHud = 3;
constexpr int kTabFreeCam = 4;
constexpr int kTabMods = 5;
constexpr int kTabSystem = 6;
constexpr int kTabDebug = 7;
constexpr int kTabCount = 8;
constexpr const char* kTabNames[kTabCount] = {"Gameplay", "Controls",  "Display", "HUD",
                                              "Free Camera", "Mods", "System",  "Debug"};
// The list's rows are not Items: row id kItemTabBase + page number.
constexpr int kItemTabBase = 2000;
bool is_tab_row(int item) { return item >= kItemTabBase; }
// Number of rows in one of the fixed pages above.
template <size_t N>
constexpr int row_count(const int (&)[N]) {
    return static_cast<int>(N);
}

// Mods tab rows are not Items: row id kItemModBase + mod * kModRowStride + r, where r 0 is the mod's
// on/off row and r 1.. its toggle options (mod_host_switch.cpp numbers both).
constexpr int kItemModBase = 1000;
constexpr int kModRowStride = 32;
bool is_mod_row(int item) { return item >= kItemModBase && item < kItemTabBase; }

// Mods built into the NRO (switch/src/mod_host_switch.cpp), the ones with a folder in mods/.
extern "C" int sfaModsCount(void);
extern "C" const char* sfaModsName(int i);
extern "C" int sfaModsEnabled(int i);
extern "C" int sfaModsBootEnabled(int i);
extern "C" int sfaModsRestartPending(void);
extern "C" void sfaModsSetEnabled(int i, int on);
extern "C" int sfaModsToggleCount(int i);
extern "C" const char* sfaModsToggleName(int i, int t);
extern "C" int sfaModsToggleValue(int i, int t);
extern "C" void sfaModsSetToggle(int i, int t, int on);

// Gameplay tweaks (Mods tab). Saved in switch_menu.ini; the game code reads them every frame through the
// extern "C" sfaTweak* functions at the end of this file, so changes apply at once.
bool sRumbleBlur = false;
bool sFreeAim = false;
bool sAimSlowdown = false;
int sAimSensitivity = 100;  // percent, 10..200 in steps of 10
bool sFastClimb = false;
bool sWallJump = false;
bool sAutoSave = false;
// Crosshair Colour: 0 Default (the texture's own colours), else a solid colour from kCrosshairRgb. New
// colours go at the end so the numbers already saved in switch_menu.ini keep their colour.
int sCrosshairColor = 0;
constexpr int kCrosshairCount = 9;
constexpr const char* kCrosshairNames[kCrosshairCount] = {"Default", "White", "Red",  "Yellow", "Green",
                                                          "Cyan",    "Blue",  "Pink", "Black"};
constexpr unsigned kCrosshairRgb[kCrosshairCount] = {0,        0xFFFFFF, 0xFF4040, 0xFFE040, 0x50FF50,
                                                     0x40F0FF, 0x5090FF, 0xFF70DC, 0x000000};
// Set in sfaTweakCrosshairColor's result to mark "tint on", so black (0x000000) is told apart from Default.
constexpr unsigned kCrosshairTintOn = 0x01000000u;
// Extra buttons (Switch buttons the GameCube pad did not have), on by default as they change nothing until
// pressed. A feature turns itself off while its button is bound to a GameCube button in Button Mapping.
// Fast Run: index into kFastRunPercent, 0 off. Fox's top speed on foot and in water while L is held.
int sFastRun = 2;
constexpr int kFastRunCount = 5;
constexpr int kFastRunPercent[kFastRunCount] = {0, 125, 150, 175, 200};
bool sQuickTurn = true;   // tap L: turn round
// Minimap Opacity: 0..100 % in steps of 10; 100 is the stock minimap. Scales the box, map, compass, text and icon.
int sMinimapOpacity = 100;
// Hide HUD: the always-on HUD is not drawn (health, magic, counters, A/B/Y buttons, Tricky's icon, minimap).
// What only shows when needed stays: crosshair, C-menu, dialogue, air meter, D-Pad Spells panel, pause menu.
bool sHideHud = false;
// Left / Right Stick Sensitivity: a response curve on each stick (10..200 %, steps of 10) before the game reads
// it. 100 is unchanged. Full tilt always stays full tilt: below 100 small and medium pushes give less (finer walking,
// aiming and camera nudges), above 100 they give more (full speed sooner). The right stick's covers the C-Stick and
// the free camera.
int sLeftStickSens = 100;
int sRightStickSens = 100;

// The curve's exponent for a sensitivity percent: 10 % -> 3, 50 % -> about 2.1, 100 % -> 1 (linear), 200 % -> 0.5.
static float stick_curve_exponent(int pct) {
    return pct <= 100 ? 1.0f + static_cast<float>(100 - pct) / 45.0f : 100.0f / static_cast<float>(pct);
}

// Applies the curve to one stick (x, y as -1..1): the deflection's length becomes length^k, the direction is kept
// (a radial curve, so diagonals are not bent towards the axes). Lengths past 1 (square-gate corners) clamp to 1.
static void apply_stick_curve(float& x, float& y, int pct) {
    const float len = std::sqrt(x * x + y * y);
    if (pct == 100 || len <= 0.0f) {
        return;  // 100 % is the game's own response, untouched
    }
    const float clamped = len > 1.0f ? 1.0f : len;
    const float scale = std::pow(clamped, stick_curve_exponent(pct)) / len;
    x *= scale;
    y *= scale;
}

// The same curve on a GameCube stick pair (s8, -127..127 from Aurora's to_stick), rounded and clamped back.
static void apply_stick_curve_s8(s8& x, s8& y, int pct) {
    float fx = static_cast<float>(x) / 127.0f, fy = static_cast<float>(y) / 127.0f;
    apply_stick_curve(fx, fy, pct);
    const long ix = std::lround(fx * 127.0f), iy = std::lround(fy * 127.0f);
    x = static_cast<s8>(ix > 127 ? 127 : ix < -127 ? -127 : ix);
    y = static_cast<s8>(iy > 127 ? 127 : iy < -127 ? -127 : iy);
}
// Free Camera: 0 Off, 1 Press R Stick (the press turns it on / off, B off too), 2 Always (on whenever the normal
// camera runs; the L Stick press then steps through the L Stick Cycle and the D-Pad steers the C-menu in Items).
int sFreeCamera = 1;
constexpr const char* kFreeCameraNames[3] = {"Off", "Press R Stick", "Always"};
bool sFreeCamInvertX = false;  // Invert Free Camera X / Y: flip the stick for the free camera only
bool sFreeCamInvertY = false;
// L Stick Cycle (Free Camera: Always): which D-Pad modes the L Stick press steps through. Items is always in it,
// as the right stick no longer opens the C-menu then.
bool sCycleMap = true;
bool sCycleSpells = true;
bool sCycleTricky = true;
bool sSpellPad = true;    // left stick press: D-Pad spells
// Freeze Blast Crosshair: the aim crosshair also shows while Freeze Blast is the staff's selected spell.
bool sFreezeCrosshair = false;
// Widescreen HUD edge distance (port/src/fh_hud_aspect.c): 0 Default (the game's 4:3 margins), 1 Reduced,
// 2 Minimal. Applies at once.
extern "C" void fhHudEdgeSetLevel(int level);
extern "C" int fhHudEdgeLevel(void);
constexpr const char* kHudEdgeNames[3] = {"Default", "Reduced", "Minimal"};

// The pages shown, in list and L / R order; returns how many (all of them, Debug only with debug_menu=1).
int visible_tabs(int out[kTabCount]) {
    int n = 0;
    for (int t = 0; t < kTabCount; ++t) {
        if (t != kTabDebug || sShowDebug) {
            out[n++] = t;
        }
    }
    return n;
}

extern "C" void sfaUpdaterStatus(char* out, size_t size);
extern "C" int sfaUpdaterState(int* percent, char* tag, size_t tagSize);
extern "C" const char* sfaUpdaterVersion(void);
extern "C" const char sfa_nx_build_stamp[];  // main_sfa.cpp: __DATE__ " " __TIME__ of this build (footer)
extern "C" void sfaUpdaterActivate(void);
extern "C" void sfaUpdaterOfferShaders(void);
extern "C" unsigned sfaShaderDbVersion(void);  // shaderdb_switch.cpp: installed database version, 0 none
extern "C" int sfaShaderDbPending(void);       // a downloaded database waits for the next start
extern "C" void sfaRelaunch(void);  // switch/src/updater_switch.cpp: quits and starts this NRO again
extern "C" void aurora_switch_set_docked_res(int value);  // switch/deko/device.cpp
// Widescreen HUD (port/src/fh_hud_aspect.c): on draws the UI unstretched in the game's 16:9 mode, off keeps
// the original stretched UI; switch_menu.ini hud_aspect, on by default.
extern "C" void fhHudAspectSetEnabled(int on);
extern "C" int fhHudAspectEnabled(void);

// Docked Resolution: 0 720p (the system scales it to the TV), 1 900p, 2 1080p (switch_menu.ini docked_res).
// Handheld always renders at 720p.
int sDockedRes = 0;
constexpr const char* kDockedResNames[3] = {"720p", "900p", "1080p"};

// Each item's label, in English (tr() translates it), Title Case like the game's own menus. Used for the
// rows (draw_menu) and to order the pages A-Z (tab_items).
const char* const kItemLabels[kItemCount] = {"Show FPS",      "Invert Look",   "Rumble",        "Profiler",
                                      "Threads",       "Audio Thread",         "Frame Overlap", "Frame Step",
                                      "Pacing",        "Renderer",
                                      "GPU Clock",     "Render Compression",   "Z-Cull",        "Texture BC1",   "HD Textures",   "Docked Resolution", "Widescreen HUD",
                                      "Language",      "Button Mapping", "Shader Tour",         "Clear Shader Cache", "Shader Pack", "Updates",        "Extra Logging",
                                      "Rumble Blur",   "Free Aim",      "Aim Slowdown (Hold R)",  "Aim Sensitivity",
                                      "Fast Climbing", "Jump Off Wall",     "Autosave",      "Crosshair Colour",
                                      "Freeze Blast Crosshair", "Fast Run (Hold L)",    "Quick Turn (Tap L)",
                                      "Free Camera", "D-Pad Spells (Press L Stick)",
                                      "Invert Free Camera X", "Invert Free Camera Y", "L Stick Cycle: Map",
                                      "L Stick Cycle: Spells", "L Stick Cycle: Tricky", "L Stick Cycle: Items",
                                      "HUD Edge Distance", "Minimap Opacity", "Hide HUD",
                                      "Left Stick Sensitivity", "Right Stick Sensitivity",
                                      "Restart",       "Close"};

// The next letter of a label for A-Z ordering: ASCII upper-cased, and the accented Latin letters of the menu's
// languages (two-byte UTF-8, C3 80..BF = U+00C0..U+00FF) as their plain letter, so "Échelle" sorts under E.
unsigned sort_letter(const unsigned char*& p) {
    unsigned c = *p++;
    if (c == 0xC3 && *p != 0) {
        static const char kBase[] = "AAAAAAACEEEEIIIIDNOOOOO OUUUUYTS";  // by (second byte & 0x1F)
        c = static_cast<unsigned char>(kBase[*p++ & 0x1F]);
    } else if (c >= 'a' && c <= 'z') {
        c -= 'a' - 'A';
    }
    return c;
}

// True when label a comes before label b A-Z (sort_letter by letter; the shorter first on a tie).
bool label_before(const char* a, const char* b) {
    const unsigned char* pa = reinterpret_cast<const unsigned char*>(a);
    const unsigned char* pb = reinterpret_cast<const unsigned char*>(b);
    while (*pa != 0 && *pb != 0) {
        const unsigned ca = sort_letter(pa), cb = sort_letter(pb);
        if (ca != cb) {
            return ca < cb;
        }
    }
    return *pa == 0 && *pb != 0;
}

bool restart_pending();

// The rows of one page (or of the list, kTabHome) and how many there are. While a changed setting needs a
// restart, a Restart row is inserted just above Close / Back (the last row of every page).
const int* tab_items(int tab, int* count) {
    static int rows[32];
    static int modRows[32];
    const int* base = kDebugItems;
    int n = row_count(kDebugItems);
    if (tab == kTabGameplay) {
        base = kGameplayItems;
        n = row_count(kGameplayItems);
    } else if (tab == kTabControls) {
        base = kControlsItems;
        n = row_count(kControlsItems);
    } else if (tab == kTabDisplay) {
        base = kDisplayItems;
        n = row_count(kDisplayItems);
    } else if (tab == kTabHud) {
        base = kHudItems;
        n = row_count(kHudItems);
    } else if (tab == kTabFreeCam) {
        base = kFreeCamItems;
        n = row_count(kFreeCamItems);
    } else if (tab == kTabSystem) {
        base = kSystemItems;
        n = row_count(kSystemItems);
    }
    if (tab == kTabFreeCam && sFreeCamera != 2) {
        // the L Stick Cycle rows only matter with Free Camera: Always; the page keeps its own order
        static int camRows[32];
        int kept = 0;
        for (int r = 0; r < n; ++r) {
            if (base[r] < kItemCycleMap || base[r] > kItemCycleItems) {
                camRows[kept++] = base[r];
            }
        }
        base = camRows;
        n = kept;
    }
    if (tab == kTabGameplay || tab == kTabControls || tab == kTabDisplay || tab == kTabHud || tab == kTabSystem) {
        // These pages are listed A-Z by the label in the menu's language (Free Camera and Debug keep their own
        // order); Close / Back stays the last row.
        static int sorted[32];
        std::memcpy(sorted, base, sizeof(int) * n);
        std::stable_sort(sorted, sorted + n - 1,
                         [](int x, int y) { return label_before(tr(kItemLabels[x]), tr(kItemLabels[y])); });
        base = sorted;
    } else if (tab == kTabHome) {
        // One row per shown page, then Close.
        int shown[kTabCount];
        const int pages = visible_tabs(shown);
        n = 0;
        for (int t = 0; t < pages; ++t) {
            modRows[n++] = kItemTabBase + shown[t];
        }
        modRows[n++] = kItemClose;
        base = modRows;
    }
    if (tab == kTabMods) {
        // HD Textures, then each code mod's on/off row and its toggles while it is on; built every frame
        // since the mods' rows come and go.
        // 21 rows at most, so with Restart and Back the page fits the panel (kMaxPanelRows 24).
        n = 0;
        modRows[n++] = kItemHdTextures;
        for (int m = 0; m < sfaModsCount() && n < 21; ++m) {
            modRows[n++] = kItemModBase + m * kModRowStride;
            if (sfaModsEnabled(m)) {
                for (int t = 0; t < sfaModsToggleCount(m) && t + 1 < kModRowStride && n < 21; ++t) {
                    modRows[n++] = kItemModBase + m * kModRowStride + 1 + t;
                }
            }
        }
        modRows[n++] = kItemClose;
        base = modRows;
    }
    if (!restart_pending()) {
        *count = n;
        return base;
    }
    std::memcpy(rows, base, sizeof(int) * (n - 1));
    rows[n - 1] = kItemRestart;
    rows[n] = kItemClose;
    *count = n + 1;
    return rows;
}

// Threads: the placement policies offered, in menu order (perf_switch.cpp numbers: 3 tuned, 4 game,
// 2 split, 0 baseline). Applied at once to the running threads; saved as threads=<number>.
constexpr int kPolicies[] = {3, 4, 2, 0};
constexpr int kPolicyCount = 4;

// Read by switch/deko/shaders.cpp at start: moves dksh_local.bin aside and compiles the shaders again.
constexpr const char* kClearShadersPath = "sdmc:/switch/SFA-NX/config/clear_shader_cache";
// True when the clear-shader-cache flag file exists.
bool shader_clear_pending() {
    FILE* f = std::fopen(kClearShadersPath, "r");
    if (f != nullptr) {
        std::fclose(f);
    }
    return f != nullptr;
}
bool sClearShaders; // the flag file exists
// Test runs (Ryujinx) only: switch_menu.ini shader_tour=<first warp> starts the tour once the player has
// existed for a few seconds. Read, never written.
int sTourAutoStart = -1;
int sTourAutoFrames;
bool sTourRefused;  // the last start had no player (shown on the menu line)
// First-start offer to download the shader pack (draw_offer / update_offer): 0 hidden, 1 asking,
// 2 checking and downloading, 3 done or failed (message; A/B close or restart). Shown once per run, a few
// seconds after start, while no pack is installed or waiting and switch_menu.ini shader_offer is not 0.
int sOffer;
int sOfferRow;
int sOfferFrames;
bool sOfferShown;
bool sOfferDownloadStarted;
// Test runs (Ryujinx save tour, switch/tools/ryujinx-save-tour.py) only: switch_menu.ini
// shader_capture=<hops> taps A until the card's save is loaded, captures shaders where it starts plus up
// to <hops> far spots in the same map (shader_tour_switch.c capture mode), then quits the app. Read,
// never written. -1: off.
int sCaptureHops = -1;
int sCaptureFrames;
bool sCaptureStarted;
// Test runs (Ryujinx) only: switch_menu.ini shader_warmup=1 stays on the title screen while Aurora's
// start-up warm-up builds every pipeline recipe of the seed (each recipe without a DKSH is compiled by
// uam and appended to dksh_local.bin), then quits once both compile queues have stayed empty for 20 s.
// Read, never written. Builds the DKSH for recipes that came from elsewhere (e.g. PC caches).
bool sWarmup;
int sWarmupFrames;      // frames since start
int sWarmupQuiet;       // frames in a row with nothing queued and no counter change
unsigned sWarmupShaders, sWarmupPipes;  // the counters at the last frame

// ---- button mapping -------------------------------------------------------------------------------------

// A Switch control: an SDL gamepad button (0..), ZL/ZR (kTrigger + SDL axis), or nothing.
constexpr int kNone = -1;
constexpr int kTrigger = 100;

struct GcButton {
    const char* name;
    PADButton bit;
};
constexpr GcButton kGc[PAD_BUTTON_COUNT] = {
    {"A", PAD_BUTTON_A},          {"B", PAD_BUTTON_B},           {"X", PAD_BUTTON_X},
    {"Y", PAD_BUTTON_Y},          {"Z", PAD_TRIGGER_Z},          {"L", PAD_TRIGGER_L},
    {"R", PAD_TRIGGER_R},         {"Start", PAD_BUTTON_START},   {"D-Pad Up", PAD_BUTTON_UP},
    {"D-Pad Down", PAD_BUTTON_DOWN}, {"D-Pad Left", PAD_BUTTON_LEFT}, {"D-Pad Right", PAD_BUTTON_RIGHT},
};
enum MapRow { kRowReset = PAD_BUTTON_COUNT, kRowBack, kRowCount };

bool sMapPage;            // the menu shows the mapping page
int sMapSelected;
int sCapture = -1;        // GameCube button waiting for a Switch control, or -1
bool sCaptureArmed;       // everything was released since the capture started
int sSources[PAD_BUTTON_COUNT];
int sDefaults[PAD_BUTTON_COUNT];
bool sCustom;             // sSources differs from the defaults (saved as "map=")
bool sLoadedCustom;       // the ini had a map= line, applied when the controller appears
SDL_Gamepad* sMapPad;     // controller the mapping was applied to
PADStatus sLastStatus;    // port 1 as PADRead returned it (before the menu clears it)

// The SDL controller Aurora assigned to GameCube port 1, or null.
SDL_Gamepad* port0_gamepad() {
    const s32 index = PADGetIndexForPort(0);
    return index >= 0 ? PADGetSDLGamepadForIndex(static_cast<u32>(index)) : nullptr;
}

// GameCube L and R are also analog triggers, so they have an axis mapping as well as a button mapping.
bool is_trigger_bit(PADButton bit) { return bit == PAD_TRIGGER_L || bit == PAD_TRIGGER_R; }

// Accepts the values a saved "map=" line may contain (- is reserved for the menu itself).
bool valid_source(int s) {
    return s == kNone || (s >= 0 && s < SDL_GAMEPAD_BUTTON_COUNT && s != SDL_GAMEPAD_BUTTON_BACK) ||
           s == kTrigger + SDL_GAMEPAD_AXIS_LEFT_TRIGGER || s == kTrigger + SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
}

// Aurora's current table for port 1 as one source per GameCube button.
bool read_aurora_sources(int out[PAD_BUTTON_COUNT]) {
    u32 nb = 0, na = 0;
    PADButtonMapping* buttons = PADGetButtonMappings(0, &nb);
    PADAxisMapping* axes = PADGetAxisMappings(0, &na);
    if (buttons == nullptr || axes == nullptr) {
        return false;
    }
    for (int i = 0; i < PAD_BUTTON_COUNT; ++i) {
        out[i] = kNone;
        for (u32 j = 0; j < nb; ++j) {
            if (buttons[j].padButton == kGc[i].bit && buttons[j].nativeButton < SDL_GAMEPAD_BUTTON_COUNT) {
                out[i] = static_cast<int>(buttons[j].nativeButton);
            }
        }
        if (out[i] == kNone && is_trigger_bit(kGc[i].bit)) {
            const PADAxis axis = kGc[i].bit == PAD_TRIGGER_L ? PAD_AXIS_TRIGGER_L : PAD_AXIS_TRIGGER_R;
            for (u32 j = 0; j < na; ++j) {
                if (axes[j].padAxis != axis) {
                    continue;
                }
                if (axes[j].nativeAxis.nativeAxis >= 0) {
                    out[i] = kTrigger + axes[j].nativeAxis.nativeAxis;
                } else if (axes[j].nativeButton >= 0) {
                    out[i] = axes[j].nativeButton;
                }
            }
        }
    }
    return true;
}

// Writes sSources into Aurora's mapping table for port 1. For L/R, a ZL/ZR source becomes the analog axis
// (so the game sees how far the trigger is pressed) and a button source drives the axis fully.
void apply_sources() {
    for (int i = 0; i < PAD_BUTTON_COUNT; ++i) {
        const int s = sSources[i];
        const bool button = s >= 0 && s < kTrigger;
        PADSetButtonMapping(0, PADButtonMapping{button ? static_cast<u32>(s) : PAD_NATIVE_BUTTON_INVALID, kGc[i].bit});
        if (is_trigger_bit(kGc[i].bit)) {
            PADAxisMapping axis{};
            axis.padAxis = kGc[i].bit == PAD_TRIGGER_L ? PAD_AXIS_TRIGGER_L : PAD_AXIS_TRIGGER_R;
            axis.nativeAxis.sign = AXIS_SIGN_POSITIVE;
            axis.nativeAxis.nativeAxis = s >= kTrigger ? s - kTrigger : SDL_GAMEPAD_AXIS_INVALID;
            axis.nativeButton = button ? s : SDL_GAMEPAD_BUTTON_INVALID;
            PADSetAxisMapping(0, axis);
        }
    }
}

// Once per frame: when a (new) controller is on port 1, take its defaults and apply the saved mapping.
void sync_mapping() {
    SDL_Gamepad* pad = port0_gamepad();
    if (pad == sMapPad) {
        return;
    }
    sMapPad = pad;
    // Every controller change on port 1 goes in the log (rare, and it explains input problems in reports).
    const char* padName = pad != nullptr ? SDL_GetGamepadName(pad) : nullptr;
    std::printf("[sfa-nx] controller on port 1: %s\n",
                pad == nullptr ? "none" : padName != nullptr ? padName : "(unnamed)");
    if (pad == nullptr || !read_aurora_sources(sDefaults)) {
        return;
    }
    if (sLoadedCustom) {
        apply_sources();
        sCustom = std::memcmp(sSources, sDefaults, sizeof(sSources)) != 0;
    } else {
        std::memcpy(sSources, sDefaults, sizeof(sSources));
    }
    std::printf("[sfa-nx] button mapping: %s\n", sCustom ? "custom" : "defaults");
}

// Display name of a Switch control for the mapping page.
const char* switch_name(int s) {
    static char buf[32];
    if (s == kNone) {
        return "(none)";
    }
    if (s == kTrigger + SDL_GAMEPAD_AXIS_LEFT_TRIGGER) {
        return "ZL";
    }
    if (s == kTrigger + SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) {
        return "ZR";
    }
    const auto b = static_cast<SDL_GamepadButton>(s);
    switch (b) {
    case SDL_GAMEPAD_BUTTON_SOUTH:
    case SDL_GAMEPAD_BUTTON_EAST:
    case SDL_GAMEPAD_BUTTON_WEST:
    case SDL_GAMEPAD_BUTTON_NORTH: {
        // the letter printed on the button (SDL's positions follow the Xbox layout)
        const SDL_GamepadButtonLabel label = sMapPad != nullptr ? SDL_GetGamepadButtonLabel(sMapPad, b)
                                                                : SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN;
        switch (label) {
        case SDL_GAMEPAD_BUTTON_LABEL_A: return "A";
        case SDL_GAMEPAD_BUTTON_LABEL_B: return "B";
        case SDL_GAMEPAD_BUTTON_LABEL_X: return "X";
        case SDL_GAMEPAD_BUTTON_LABEL_Y: return "Y";
        default: break;
        }
        static const char* const pos[4] = {"Bottom face", "Right face", "Left face", "Top face"};
        return pos[b - SDL_GAMEPAD_BUTTON_SOUTH];
    }
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return "L";
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return "R";
    case SDL_GAMEPAD_BUTTON_START: return "+";
    case SDL_GAMEPAD_BUTTON_BACK: return "-";
    case SDL_GAMEPAD_BUTTON_GUIDE: return "Home";
    case SDL_GAMEPAD_BUTTON_MISC1: return "Capture";
    case SDL_GAMEPAD_BUTTON_LEFT_STICK: return "Left stick press";
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return "Right stick press";
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return "D-Pad Up";
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return "D-Pad Down";
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return "D-Pad Left";
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return "D-Pad Right";
    default: break;
    }
    const char* sdl = SDL_GetGamepadStringForButton(b);
    std::snprintf(buf, sizeof(buf), "%s", sdl != nullptr ? sdl : "?");
    return buf;
}

// True when ZL/ZR is pressed further than `frac` of its travel.
bool trigger_down(SDL_Gamepad* pad, SDL_GamepadAxis axis, float frac) {
    return pad != nullptr && SDL_GetGamepadAxis(pad, axis) > static_cast<Sint16>(32767 * frac);
}

void save_settings();

void assign(int gc, int source) {
    // a Switch control drives one GameCube button: the one that had it takes this button's old control
    for (int j = 0; j < PAD_BUTTON_COUNT; ++j) {
        if (j != gc && sSources[j] == source && source != kNone) {
            sSources[j] = sSources[gc];
        }
    }
    sSources[gc] = source;
    sCustom = std::memcmp(sSources, sDefaults, sizeof(sSources)) != 0;
    sLoadedCustom = sCustom;
    apply_sources();
    save_settings();
    std::printf("[sfa-nx] button mapping: GC %s = %s\n", kGc[gc].name, switch_name(source));
}

// Capture mode: the first Switch control pressed after everything was let go (- cancels).
void update_capture(SDL_Gamepad* pad, const bool down[], const bool pressed[]) {
    if (pressed[SDL_GAMEPAD_BUTTON_BACK]) {
        sCapture = -1;
        return;
    }
    const bool zl = trigger_down(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 0.6f);
    const bool zr = trigger_down(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 0.6f);
    if (!sCaptureArmed) {
        bool any = zl || zr || trigger_down(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 0.3f) ||
                   trigger_down(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 0.3f);
        for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; ++b) {
            any = any || down[b];
        }
        sCaptureArmed = !any;
        return;
    }
    int source = kNone;
    for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT && source == kNone; ++b) {
        if (pressed[b] && b != SDL_GAMEPAD_BUTTON_GUIDE) {
            source = b;
        }
    }
    if (source == kNone && zl) {
        source = kTrigger + SDL_GAMEPAD_AXIS_LEFT_TRIGGER;
    }
    if (source == kNone && zr) {
        source = kTrigger + SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
    }
    if (source != kNone) {
        assign(sCapture, source);
        sCapture = -1;
    }
}

// ---- GPU clock --------------------------------------------------------------------------------------------

// GPU clock: apm performance configuration 0x92220008 is one of the console's own handheld profiles (CPU
// 1020 MHz, GPU 460.8 MHz, memory 1331.2 MHz), not an overclock; homebrew normally gets the 307.2 MHz
// default. 0x00020004 (GPU 384 MHz) is the fallback if the first is refused. The original configuration is
// saved so turning the option off restores it.
constexpr u32 kGpuBoostConf = 0x92220008;
constexpr u32 kGpuBoostFallback = 0x00020004;
bool sApmReady;
bool sApmSaved;
u32 sApmOriginal;
bool sClkrstTried;  // clkrstInitialize attempted (once, by log_clocks)
bool sClkrstReady;  // clkrst open; closed again by sfaSwitchMenuReleaseServices
bool sClockChecked;   // the start-up check for a clock tool has run (once per process)
bool sExternalClock;  // a clock tool (sys-clk, Horizon-OC) had the GPU above stock at start: leave apm alone

// Current clock of one module (CPU, GPU, memory) in MHz, or 0 if clkrst is unavailable (as in Ryujinx).
u32 clock_mhz(PcvModuleId module) {
    ClkrstSession session;
    u32 hz = 0;
    if (R_SUCCEEDED(clkrstOpenSession(&session, module, 3))) {
        clkrstGetClockRate(&session, &hz);
        clkrstCloseSession(&session);
    }
    return hz / 1000000;
}

// Logs the real clocks and the active apm configuration, to confirm a clock change took effect.
void log_clocks(const char* when) {
    // Opened once on first use; the restart path closes it (sfaSwitchMenuReleaseServices).
    if (!sClkrstTried) {
        sClkrstTried = true;
        sClkrstReady = R_SUCCEEDED(clkrstInitialize());
    }
    const bool clkrstReady = sClkrstReady;
    ApmPerformanceMode mode = ApmPerformanceMode_Invalid;
    u32 conf = 0;
    if (sApmReady) {
        apmGetPerformanceMode(&mode);
        apmGetPerformanceConfiguration(mode, &conf);
    }
    if (clkrstReady) {
        std::printf("[sfa-nx] clocks %s: CPU %u MHz, GPU %u MHz, EMC %u MHz, mode %d, configuration 0x%08X\n", when,
                    clock_mhz(PcvModuleId_CpuBus), clock_mhz(PcvModuleId_GPU), clock_mhz(PcvModuleId_EMC), (int)mode,
                    conf);
    } else {
        std::printf("[sfa-nx] clocks %s: clkrst unavailable, mode %d, configuration 0x%08X\n", when, (int)mode, conf);
    }
}

// Applies the GPU clock setting (called at startup and when the option changes).
// Passes the Rumble setting to the Switch SDL driver. Turning it off also stops a rumble already running on
// every open controller (the driver sends silence while the hint is 0).
void apply_rumble() {
    SDL_SetHint("SDL_SWITCH_RUMBLE", sRumble ? "1" : "0");
    if (!sRumble) {
        int count = 0;
        SDL_JoystickID* ids = SDL_GetGamepads(&count);
        for (int i = 0; ids != nullptr && i < count; ++i) {
            if (SDL_Gamepad* pad = SDL_GetGamepadFromID(ids[i])) {
                SDL_RumbleGamepad(pad, 0, 0, 0);
            }
        }
        SDL_free(ids);
    }
    std::printf("[sfa-nx] rumble: %s\n", sRumble ? "on" : "off");
}

void apply_gpu_clock() {
    if (!sApmReady) {
        sApmReady = R_SUCCEEDED(apmInitialize());
    }
    if (!sClockChecked) {
        // Before we change anything: if the GPU already runs above the stock clock for this mode (307 MHz
        // handheld, 768 MHz docked), an overclock tool is in charge and its clocks win. clkrst is opened the
        // same way log_clocks does; unavailable (Ryujinx) reads 0, which counts as stock.
        sClockChecked = true;
        if (!sClkrstTried) {
            sClkrstTried = true;
            sClkrstReady = R_SUCCEEDED(clkrstInitialize());
        }
        ApmPerformanceMode mode = ApmPerformanceMode_Normal;
        if (sApmReady) {
            apmGetPerformanceMode(&mode);
        }
        const u32 stock = mode == ApmPerformanceMode_Boost ? 768 : 307;
        const u32 gpu = sClkrstReady ? clock_mhz(PcvModuleId_GPU) : 0;
        sExternalClock = gpu > stock;
        if (sExternalClock) {
            std::printf("[sfa-nx] clocks: GPU already at %u MHz (stock %u), leaving the clock to the system\n", gpu,
                        stock);
        }
    }
    if (sExternalClock) {
        log_clocks("(GPU clock external)");
        return;
    }
    if (sApmReady && !sApmSaved) {
        sApmSaved = R_SUCCEEDED(apmGetPerformanceConfiguration(ApmPerformanceMode_Normal, &sApmOriginal));
    }
    if (sApmReady && sApmSaved) {
        if (sGpuBoost) {
            if (R_FAILED(apmSetPerformanceConfiguration(ApmPerformanceMode_Normal, kGpuBoostConf))) {
                apmSetPerformanceConfiguration(ApmPerformanceMode_Normal, kGpuBoostFallback);
            }
        } else {
            apmSetPerformanceConfiguration(ApmPerformanceMode_Normal, sApmOriginal);
        }
    }
    log_clocks(sGpuBoost ? "(GPU clock 460 MHz)" : "(GPU clock system)");
}

// Version of the settings file layout, written as settings_version. 2 (v1.0.8): the GPU clock, render
// compression, Z-cull and BC1 textures became on by default. They sit on the Debug page players never see, so
// a 0 saved for them by an older version was only the old default.
constexpr int kSettingsVersion = 2;
bool sMigrated;  // migrate_settings has run (once per process)

// Brings an older switch_menu.ini up to kSettingsVersion, once, before anything reads it (the renderer reads
// some keys at start through ini_value, before the menu's load_settings). The new values are appended: every
// reader takes the last line for a key, so they win over the old ones, and the next save rewrites the file.
void migrate_settings() {
    if (sMigrated) {
        return;
    }
    sMigrated = true;
    FILE* f = std::fopen(kSettingsPath, "r");
    if (f == nullptr) {
        return;  // no file: the built-in defaults are already the new ones
    }
    char line[256];
    int version = 1;  // files from before settings_version have no line for it
    int v;
    while (std::fgets(line, sizeof(line), f) != nullptr) {
        if (std::sscanf(line, "settings_version=%d", &v) == 1) {
            version = v;
        }
    }
    std::fclose(f);
    if (version >= kSettingsVersion) {
        return;
    }
    f = std::fopen(kSettingsPath, "a");
    if (f == nullptr) {
        return;
    }
    // Leading newline in case the old file's last line has none.
    std::fprintf(f, "\n# settings_version 2: GPU clock, render compression, Z-cull and BC1 textures on\n"
                    "gpu_clock=1\ncompression=2\nzcull=1\ntexture_bc1=1\nsettings_version=%d\n",
                 kSettingsVersion);
    std::fclose(f);
    std::printf("[sfa-nx] settings: migrated switch_menu.ini from version %d to %d (performance options on)\n",
                version, kSettingsVersion);
}

// Default for a key with no line in the ini. The renderer and Aurora pass 0 for the performance options that
// became on by default in settings version 2; their new defaults live here so those callers need no change.
int ini_default(const char* key, int def) {
    if (std::strcmp(key, "compression") == 0) {
        return 2;  // colour + depth
    }
    if (std::strcmp(key, "zcull") == 0 || std::strcmp(key, "texture_bc1") == 0) {
        return 1;
    }
    return def;
}

// One integer "key=value" from switch_menu.ini (the last one wins); used by the renderer and Aurora to
// read the at-next-start settings through sfaSwitchMenuIniValue.
int ini_value(const char* key, int def) {
    migrate_settings();
    def = ini_default(key, def);
    FILE* f = std::fopen(kSettingsPath, "r");
    if (f == nullptr) {
        return def;
    }
    char line[256];
    char format[64];
    std::snprintf(format, sizeof(format), "%s=%%d", key);
    int value = def;
    int v;
    while (std::fgets(line, sizeof(line), f) != nullptr) {
        if (std::sscanf(line, format, &v) == 1) {
            value = v;
        }
    }
    std::fclose(f);
    return value;
}

// ---- settings -------------------------------------------------------------------------------------------

// Reads switch_menu.ini on the first menu frame and applies each setting. Unknown lines are ignored.
void load_settings() {
    sLoaded = true;
    migrate_settings();  // usually already done by the renderer's first ini_value
    sClearShaders = shader_clear_pending();
    FILE* f = std::fopen(kSettingsPath, "r");
    if (f == nullptr) {
        return;
    }
    char line[256];
    int value;
    while (std::fgets(line, sizeof(line), f) != nullptr) {
        int m[PAD_BUTTON_COUNT];
        if (std::sscanf(line, "fps=%d", &value) == 1) {
            sShowFps = value != 0;
        } else if (std::sscanf(line, "extra_logging=%d", &value) == 1) {
            sfa_log_set_extra(value);  // main_sfa.cpp applied it at start already; this keeps them in step
        } else if (std::sscanf(line, "invert_look=%d", &value) == 1) {
            sInvertLook = value != 0;
        } else if (std::sscanf(line, "threads=%d", &value) == 1) {
            for (int policy : kPolicies) {
                if (policy == value) {
                    melee_nx_perf_set_affinity(value);
                }
            }
        } else if (std::sscanf(line, "audio_thread=%d", &value) == 1) {
            fhAISetThreaded(value != 0);
        } else if (std::sscanf(line, "frame_overlap=%d", &value) == 1) {
            aurora_set_frame_overlap(value != 0);
        } else if (std::sscanf(line, "pacing=%d", &value) == 1) {
            sVsyncPace = value != 0;
        } else if (std::sscanf(line, "frame_step=%d", &value) == 1) {
            sWholeSteps = value != 0;
        } else if (std::sscanf(line, "renderer=%d", &value) == 1) {
            aurora_set_direct_renderer(value != 0);
        } else if (std::sscanf(line, "gpu_clock=%d", &value) == 1) {
            // An older file's 0 was turned into 1 by migrate_settings (settings version 2).
            sGpuBoost = value != 0;
        } else if (std::sscanf(line, "compression=%d", &value) == 1) {
            sCompression = value < 0 ? 0 : value > 2 ? 2 : value;
        } else if (std::sscanf(line, "zcull=%d", &value) == 1) {
            sZcull = value != 0;
        } else if (std::sscanf(line, "texture_bc1=%d", &value) == 1) {
            sTexBc1 = value != 0;
        } else if (std::sscanf(line, "rumble=%d", &value) == 1) {
            sRumble = value != 0;
        } else if (std::sscanf(line, "hd_textures=%d", &value) == 1) {
            sHdTextures = value != 0;
        } else if (std::sscanf(line, "hud_aspect=%d", &value) == 1) {
            fhHudAspectSetEnabled(value != 0);
        } else if (std::sscanf(line, "hud_edge=%d", &value) == 1) {
            fhHudEdgeSetLevel(value);  // clamped there
        } else if (std::sscanf(line, "rumble_blur=%d", &value) == 1) {
            sRumbleBlur = value != 0;
        } else if (std::sscanf(line, "free_aim=%d", &value) == 1) {
            sFreeAim = value != 0;
        } else if (std::sscanf(line, "aim_slowdown=%d", &value) == 1) {
            sAimSlowdown = value != 0;
        } else if (std::sscanf(line, "aim_sensitivity=%d", &value) == 1) {
            sAimSensitivity = value < 10 ? 10 : value > 200 ? 200 : value / 10 * 10;
        } else if (std::sscanf(line, "fast_climb=%d", &value) == 1) {
            sFastClimb = value != 0;
        } else if (std::sscanf(line, "wall_jump=%d", &value) == 1) {
            sWallJump = value != 0;
        } else if (std::sscanf(line, "auto_save=%d", &value) == 1) {
            sAutoSave = value != 0;
        } else if (std::sscanf(line, "crosshair_color=%d", &value) == 1) {
            sCrosshairColor = value < 0 || value >= kCrosshairCount ? 0 : value;
        } else if (std::sscanf(line, "freeze_crosshair=%d", &value) == 1) {
            sFreezeCrosshair = value != 0;
        } else if (std::sscanf(line, "minimap_opacity=%d", &value) == 1) {
            sMinimapOpacity = value < 0 ? 0 : (value > 100 ? 100 : value / 10 * 10);
        } else if (std::sscanf(line, "hide_hud=%d", &value) == 1) {
            sHideHud = value != 0;
        } else if (std::sscanf(line, "left_stick_sensitivity=%d", &value) == 1) {
            sLeftStickSens = value < 10 ? 10 : value > 200 ? 200 : value / 10 * 10;
        } else if (std::sscanf(line, "right_stick_sensitivity=%d", &value) == 1) {
            sRightStickSens = value < 10 ? 10 : value > 200 ? 200 : value / 10 * 10;
        } else if (std::sscanf(line, "fast_run=%d", &value) == 1) {
            sFastRun = value < 0 || value >= kFastRunCount ? 0 : value;
        } else if (std::sscanf(line, "quick_turn=%d", &value) == 1) {
            sQuickTurn = value != 0;
        } else if (std::sscanf(line, "free_camera=%d", &value) == 1) {
            sFreeCamera = value < 0 ? 0 : value > 2 ? 2 : value;  // 0 off, 1 press R stick, 2 always
        } else if (std::sscanf(line, "free_camera_invert_x=%d", &value) == 1) {
            sFreeCamInvertX = value != 0;
        } else if (std::sscanf(line, "free_camera_invert_y=%d", &value) == 1) {
            sFreeCamInvertY = value != 0;
        } else if (std::sscanf(line, "r_stick_cycle_map=%d", &value) == 1) {
            sCycleMap = value != 0;
        } else if (std::sscanf(line, "r_stick_cycle_spells=%d", &value) == 1) {
            sCycleSpells = value != 0;
        } else if (std::sscanf(line, "r_stick_cycle_tricky=%d", &value) == 1) {
            sCycleTricky = value != 0;
        } else if (std::sscanf(line, "spell_pad=%d", &value) == 1) {
            sSpellPad = value != 0;
        } else if (std::sscanf(line, "docked_res=%d", &value) == 1) {
            sDockedRes = value < 0 ? 0 : value > 2 ? 2 : value;
        } else if (std::sscanf(line, "language=%d", &value) == 1) {
            sLanguage = value >= 0 && value <= 5 && value != 4 ? value : 0;
        } else if (std::sscanf(line, "hd_texture_mb=%d", &value) == 1) {
            sHdTextureMb = value < 64 ? 64 : value > 1536 ? 1536 : value;
        } else if (std::sscanf(line, "shader_tour=%d", &value) == 1) {
            sTourAutoStart = value >= 0 ? value : -1;
        } else if (std::sscanf(line, "shader_pack=%d", &value) == 1) {
            sShaderPack = value != 0;
        } else if (std::sscanf(line, "shader_offer=%d", &value) == 1) {
            sShaderOffer = value != 0;
        } else if (std::sscanf(line, "shader_capture=%d", &value) == 1) {
            sCaptureHops = value >= 0 ? value : -1;
        } else if (std::sscanf(line, "shader_warmup=%d", &value) == 1) {
            sWarmup = value != 0;
        } else if (std::sscanf(line, "debug_menu=%d", &value) == 1) {
            sShowDebug = value != 0;  // shows the Debug tab (testing only)
        } else if (std::sscanf(line, "profiler=%d", &value) == 1) {
            // Test runs (Ryujinx) only: read, never written; the menu's Profiler item is not saved.
            if (value != 0) {
                sfaProfSetEnabled(1);
            }
        } else if (std::sscanf(line, "map=%d %d %d %d %d %d %d %d %d %d %d %d", &m[0], &m[1], &m[2], &m[3], &m[4],
                               &m[5], &m[6], &m[7], &m[8], &m[9], &m[10], &m[11]) == PAD_BUTTON_COUNT) {
            bool ok = true;
            for (int v : m) {
                ok = ok && valid_source(v);
            }
            if (ok) {
                std::memcpy(sSources, m, sizeof(sSources));
                sLoadedCustom = true;
            }
        }
    }
    std::fclose(f);
}

// Remembers the values this session started with and applies the GPU clock.
void load_settings_done() {
    sBootCompression = sCompression;
    sBootZcull = sZcull;
    sBootTexBc1 = sTexBc1;
    sBootHdTextures = sHdTextures;
    sBootShaderPack = sShaderPack;
    sBootLanguage = sLanguage;
    apply_gpu_clock();
    apply_rumble();
    aurora_switch_set_docked_res(sDockedRes);  // the renderer read the same ini value at start
}

// Rewrites switch_menu.ini with every setting, with # comment lines explaining the values for anyone
// editing it by hand. Test-only keys (shader_tour, profiler) are never written.
// True when a setting that only takes effect at start differs from what this run started with (the ones the
// menu marks "(restart)"), a mod was turned on or off, or the shader cache is set to be cleared.
bool restart_pending() {
    return sCompression != sBootCompression || sZcull != sBootZcull || sTexBc1 != sBootTexBc1 ||
           sHdTextures != sBootHdTextures || sLanguage != sBootLanguage || sShaderPack != sBootShaderPack ||
           sClearShaders || sfaModsRestartPending() != 0;
}

void save_settings() {
    FILE* f = std::fopen(kSettingsPath, "w");
    if (f == nullptr) {
        return;
    }
    std::fprintf(f, "fps=%d\ninvert_look=%d\n", sShowFps ? 1 : 0, sInvertLook ? 1 : 0);
    std::fprintf(f, "# rumble: 1 controller vibration on, 0 off\nrumble=%d\n", sRumble ? 1 : 0);
    std::fprintf(f, "# threads: 3 tuned, 4 game, 2 split, 0 baseline\nthreads=%d\naudio_thread=%d\n",
                 melee_nx_perf_affinity(), fhAIThreaded());
    std::fprintf(f, "frame_overlap=%d\n", aurora_frame_overlap() ? 1 : 0);
    std::fprintf(f, "# frame_step: 1 whole frames, 0 measured\nframe_step=%d\n", sWholeSteps ? 1 : 0);
    std::fprintf(f, "# pacing: 1 display vsync, 0 timer\npacing=%d\n", sVsyncPace ? 1 : 0);
    std::fprintf(f, "# renderer: 1 direct, 0 dawn\nrenderer=%d\n", aurora_direct_renderer() ? 1 : 0);
    std::fprintf(f, "# settings_version: file layout, for migrations (do not edit)\nsettings_version=%d\n",
                 kSettingsVersion);
    std::fprintf(f, "# gpu_clock: 1 460 MHz handheld (default), 0 system\ngpu_clock=%d\n", sGpuBoost ? 1 : 0);
    std::fprintf(f, "# compression: 0 off, 1 colour, 2 colour and depth (at next start)\ncompression=%d\n",
                 sCompression);
    std::fprintf(f, "zcull=%d\ntexture_bc1=%d\n", sZcull ? 1 : 0, sTexBc1 ? 1 : 0);
    std::fprintf(f, "# hd_textures: 1 load mods/*/textures (at next start); hd_texture_mb: their cache in MiB\n"
                    "hd_textures=%d\nhd_texture_mb=%d\n", sHdTextures ? 1 : 0, sHdTextureMb);
    std::fprintf(f, "# docked_res: render size when docked, 0 720p, 1 900p, 2 1080p\ndocked_res=%d\n", sDockedRes);
    std::fprintf(f, "# hud_aspect: in the game's 16:9 mode, 1 draws the HUD and menus unstretched, 0 stretched (original)\n"
                    "hud_aspect=%d\n", fhHudAspectEnabled());
    std::fprintf(f, "# hud_edge: widescreen HUD distance from the screen edges, 0 default, 1 reduced, 2 minimal\n"
                    "hud_edge=%d\n", fhHudEdgeLevel());
    std::fprintf(f, "# gameplay tweaks, 1 on, 0 off; aim_sensitivity in percent (10..200); crosshair_color 0 default,\n"
                    "# 1 white, 2 red, 3 yellow, 4 green, 5 cyan, 6 blue, 7 pink, 8 black\n"
                    "rumble_blur=%d\nfree_aim=%d\naim_slowdown=%d\naim_sensitivity=%d\nfast_climb=%d\n"
                    "wall_jump=%d\nauto_save=%d\ncrosshair_color=%d\nfreeze_crosshair=%d\n",
                 sRumbleBlur ? 1 : 0, sFreeAim ? 1 : 0, sAimSlowdown ? 1 : 0, sAimSensitivity, sFastClimb ? 1 : 0,
                 sWallJump ? 1 : 0, sAutoSave ? 1 : 0, sCrosshairColor, sFreezeCrosshair ? 1 : 0);
    std::fprintf(f, "# minimap_opacity: the minimap, 0..100 (percent, steps of 10; 100 stock)\n"
                    "minimap_opacity=%d\n", sMinimapOpacity);
    std::fprintf(f, "# hide_hud: 1 hides the always-on HUD (status bars, buttons, minimap), 0 shows it\n"
                    "hide_hud=%d\n", sHideHud ? 1 : 0);
    std::fprintf(f, "# left_stick_sensitivity / right_stick_sensitivity: percent, 10..200 in steps of 10 (100 unchanged)\n"
                    "left_stick_sensitivity=%d\nright_stick_sensitivity=%d\n", sLeftStickSens, sRightStickSens);
    std::fprintf(f, "# extra buttons: fast_run (hold L) 0 off, 1 125%%, 2 150%%, 3 175%%, 4 200%%; quick_turn (tap L),\n"
                    "# spell_pad (left stick press) 1 on, 0 off\n"
                    "fast_run=%d\nquick_turn=%d\nspell_pad=%d\n",
                 sFastRun, sQuickTurn ? 1 : 0, sSpellPad ? 1 : 0);
    std::fprintf(f, "# free_camera: 0 off, 1 right stick press, 2 always; free_camera_invert_x / _y 1 flips the stick;\n"
                    "# r_stick_cycle_map / _spells / _tricky: 1 when the right stick press (free_camera=2) steps to\n"
                    "# that D-Pad mode (items is always in the cycle)\n"
                    "free_camera=%d\nfree_camera_invert_x=%d\nfree_camera_invert_y=%d\nr_stick_cycle_map=%d\n"
                    "r_stick_cycle_spells=%d\nr_stick_cycle_tricky=%d\n",
                 sFreeCamera, sFreeCamInvertX ? 1 : 0, sFreeCamInvertY ? 1 : 0, sCycleMap ? 1 : 0,
                 sCycleSpells ? 1 : 0, sCycleTricky ? 1 : 0);
    std::fprintf(f, "# shader_pack: 1 use the shader pack (cache/shaderdb/) beside your own shaders, 0 only yours"
                    " (at next start)\nshader_pack=%d\n", sShaderPack ? 1 : 0);
    std::fprintf(f, "# shader_offer: 1 offer to download the shader pack at start while none is installed, 0 never\n"
                    "shader_offer=%d\n", sShaderOffer ? 1 : 0);
    std::fprintf(f, "# extra_logging: 1 adds detail to logs/log.txt for bug reports (leak finder, GPU samples)\n"
                    "extra_logging=%d\n", sfa_log_extra());
    std::fprintf(f, "# language (PAL disc, at next start): 0 English, 1 French, 2 German, 3 Italian, 5 Spanish\n"
                    "language=%d\n", sLanguage);
    // Kept only when enabled, so a normal ini never mentions the testing tab.
    if (sShowDebug) {
        std::fprintf(f, "# debug_menu: 1 shows the Debug tab\ndebug_menu=1\n");
    }
    if (sCustom) {
        std::fprintf(f, "# GameCube A B X Y Z L R Start Up Down Left Right: SDL button, 104 ZL, 105 ZR, -1 none\nmap=");
        for (int i = 0; i < PAD_BUTTON_COUNT; ++i) {
            std::fprintf(f, i == 0 ? "%d" : " %d", sSources[i]);
        }
        std::fprintf(f, "\n");
    }
    std::fclose(f);
}

// ---- menu -----------------------------------------------------------------------------------------------

// Any connected controller; the menu listens to all of them through the first one SDL reports.
// The pad's id is cached: update_input calls this every frame, and SDL_GetGamepads allocates the id list
// (the SDL_GetJoysticks malloc in the profiles). SDL_GetGamepadFromID is a lookup with no allocation and
// returns null once that pad is gone, which re-runs the scan; the scan also re-runs about once a second so
// "first" follows SDL's order as pads come and go.
SDL_Gamepad* first_gamepad() {
    static SDL_JoystickID sCachedId = 0;
    static int sFramesSinceScan = 0;
    if (sCachedId != 0 && ++sFramesSinceScan < 60) {
        if (SDL_Gamepad* pad = SDL_GetGamepadFromID(sCachedId)) {
            return pad;
        }
    }
    sFramesSinceScan = 0;
    sCachedId = 0;
    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    SDL_Gamepad* pad = nullptr;
    for (int i = 0; i < count && pad == nullptr; ++i) {
        pad = SDL_GetGamepadFromID(ids[i]);
        if (pad != nullptr) {
            sCachedId = ids[i];
        }
    }
    SDL_free(ids);
    return pad;
}

// The button printed with this letter (SDL's positions follow the Xbox layout).
SDL_GamepadButton button_labelled(SDL_Gamepad* pad, SDL_GamepadButtonLabel label, SDL_GamepadButton fallback) {
    for (SDL_GamepadButton b : {SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST,
                                SDL_GAMEPAD_BUTTON_NORTH}) {
        if (SDL_GetGamepadButtonLabel(pad, b) == label) {
            return b;
        }
    }
    return fallback;
}

// Changes one setting (direction -1 for D-Pad Left, otherwise forward) and saves the ini.
void toggle(int item, int direction) {
    if (item == kItemFps) {
        sShowFps = !sShowFps;
    } else if (item == kItemInvertLook) {
        sInvertLook = !sInvertLook;
    } else if (item == kItemProfiler) {
        // Cycles Off -> On -> On (small) -> Off; D-Pad Left goes the other way.
        const int state = !sfaProfEnabled() ? 0 : sProfCompact ? 2 : 1;
        const int next = (state + (direction < 0 ? 2 : 1)) % 3;
        sProfCompact = next == 2;
        sfaProfSetEnabled(next != 0);
        return; // not saved: the profiler always starts off
    } else if (item == kItemThreads) {
        int index = 0;
        for (int i = 0; i < kPolicyCount; ++i) {
            if (kPolicies[i] == melee_nx_perf_affinity()) {
                index = i;
            }
        }
        const int next = kPolicies[(index + (direction < 0 ? kPolicyCount - 1 : 1)) % kPolicyCount];
        melee_nx_perf_set_affinity(next);
        std::printf("[sfa-nx] threads: %s\n", melee_nx_perf_affinity_name(next));
    } else if (item == kItemAudio) {
        fhAISetThreaded(!fhAIThreaded());
        std::printf("[sfa-nx] audio thread: %s\n", fhAIThreaded() ? "on" : "off");
    } else if (item == kItemRenderer) {
        aurora_set_direct_renderer(!aurora_direct_renderer());
        std::printf("[sfa-nx] renderer: %s\n", aurora_direct_renderer() ? "direct" : "dawn");
    } else if (item == kItemOverlap) {
        aurora_set_frame_overlap(!aurora_frame_overlap());
        std::printf("[sfa-nx] frame overlap: %s\n", aurora_frame_overlap() ? "on" : "off");
    } else if (item == kItemFrameStep) {
        sWholeSteps = !sWholeSteps;
        std::printf("[sfa-nx] frame step: %s\n", sWholeSteps ? "whole frames" : "measured");
    } else if (item == kItemPacing) {
        sVsyncPace = !sVsyncPace;
        std::printf("[sfa-nx] pacing: %s\n", sVsyncPace ? "display vsync" : "timer");
    } else if (item == kItemGpuClock) {
        sGpuBoost = !sGpuBoost;
        apply_gpu_clock();
    } else if (item == kItemCompression) {
        sCompression = (sCompression + (direction < 0 ? 2 : 1)) % 3;
    } else if (item == kItemZcull) {
        sZcull = !sZcull;
    } else if (item == kItemTexBc1) {
        sTexBc1 = !sTexBc1;
    } else if (item == kItemHdTextures) {
        sHdTextures = !sHdTextures;
    } else if (item == kItemShaderPack) {
        sShaderPack = !sShaderPack;
    } else if (item == kItemRumble) {
        sRumble = !sRumble;
        apply_rumble();
    } else if (item == kItemDockedRes) {
        // 720p -> 900p -> 1080p (A and Right forward, Left back); the renderer follows at once.
        sDockedRes = (sDockedRes + (direction < 0 ? 2 : 1)) % 3;
        aurora_switch_set_docked_res(sDockedRes);
        std::printf("[sfa-nx] docked resolution: %s\n", kDockedResNames[sDockedRes]);
    } else if (item == kItemExtraLog) {
        sfa_log_set_extra(!sfa_log_extra());  // applies at once and logs the change
    } else if (item == kItemHudAspect) {
        fhHudAspectSetEnabled(!fhHudAspectEnabled());  // logs the new state
    } else if (item == kItemHudEdge) {
        fhHudEdgeSetLevel((fhHudEdgeLevel() + (direction < 0 ? 2 : 1)) % 3);  // logs the new level
    } else if (item == kItemRumbleBlur) {
        sRumbleBlur = !sRumbleBlur;
    } else if (item == kItemFreeAim) {
        sFreeAim = !sFreeAim;
    } else if (item == kItemAimSlowdown) {
        sAimSlowdown = !sAimSlowdown;
    } else if (item == kItemAimSensitivity) {
        // 10..200 % in steps of 10; A and Right go up, Left down, wrapping at the ends.
        sAimSensitivity += direction < 0 ? -10 : 10;
        sAimSensitivity = sAimSensitivity > 200 ? 10 : sAimSensitivity < 10 ? 200 : sAimSensitivity;
    } else if (item == kItemFastClimb) {
        sFastClimb = !sFastClimb;
    } else if (item == kItemWallJump) {
        sWallJump = !sWallJump;
    } else if (item == kItemAutoSave) {
        sAutoSave = !sAutoSave;
    } else if (item == kItemCrosshairColor) {
        // Steps through kCrosshairNames (A and Right forward, Left back), wrapping at the ends.
        sCrosshairColor = (sCrosshairColor + (direction < 0 ? kCrosshairCount - 1 : 1)) % kCrosshairCount;
    } else if (item == kItemFreezeCrosshair) {
        sFreezeCrosshair = !sFreezeCrosshair;
    } else if (item == kItemMinimapOpacity) {
        // 0% -> 10% ... -> 100% -> 0% (A and Right forward, Left back)
        sMinimapOpacity = (sMinimapOpacity + (direction < 0 ? 100 : 10)) % 110;
    } else if (item == kItemHideHud) {
        sHideHud = !sHideHud;
    } else if (item == kItemLeftStickSens || item == kItemRightStickSens) {
        // 10..200 % in steps of 10; A and Right go up, Left down, wrapping at the ends.
        int& sens = item == kItemLeftStickSens ? sLeftStickSens : sRightStickSens;
        sens += direction < 0 ? -10 : 10;
        sens = sens > 200 ? 10 : sens < 10 ? 200 : sens;
    } else if (item == kItemFastRun) {
        // Steps through kFastRunPercent (A and Right forward, Left back), wrapping at the ends.
        sFastRun = (sFastRun + (direction < 0 ? kFastRunCount - 1 : 1)) % kFastRunCount;
    } else if (item == kItemQuickTurn) {
        sQuickTurn = !sQuickTurn;
    } else if (item == kItemFreeCamera) {
        // Off -> Press R Stick -> Always (A and Right forward, Left back)
        sFreeCamera = (sFreeCamera + (direction < 0 ? 2 : 1)) % 3;
    } else if (item == kItemFreeCamInvertX) {
        sFreeCamInvertX = !sFreeCamInvertX;
    } else if (item == kItemFreeCamInvertY) {
        sFreeCamInvertY = !sFreeCamInvertY;
    } else if (item == kItemCycleMap) {
        sCycleMap = !sCycleMap;
    } else if (item == kItemCycleSpells) {
        sCycleSpells = !sCycleSpells;
    } else if (item == kItemCycleTricky) {
        sCycleTricky = !sCycleTricky;
    } else if (item == kItemCycleItems) {
        // always in the cycle: nothing to change
    } else if (item == kItemSpellPad) {
        sSpellPad = !sSpellPad;
    } else if (item == kItemLanguage) {
        // Step through kLanguages (A and Right forward, Left back).
        constexpr int n = sizeof(kLanguages) / sizeof(kLanguages[0]);
        int at = 0;
        while (at < n && kLanguages[at] != sLanguage) {
            ++at;
        }
        sLanguage = kLanguages[(at + (direction < 0 ? n - 1 : 1)) % n];
    } else if (item == kItemShaderCache) {
        if (sClearShaders) {
            sClearShaders = std::remove(kClearShadersPath) != 0;
        } else if (FILE* f = std::fopen(kClearShadersPath, "w")) {
            std::fputs("1\n", f);
            std::fclose(f);
            sClearShaders = true;
        }
        return;
    } else if (item == kItemTour) {
        if (sfaShaderTourActive()) {
            sfaShaderTourStop();
        } else {
            if (direction == 0) {
                sTourRefused = sfaShaderTourStart(sfaShaderTourResumeWarp()) == 0;
            } else {
                // Left/Right: pick route 1, 2 or 3 (where each map's stop lands); it starts from the first warp
                sfaShaderTourSetRoute(sfaShaderTourRoute() + direction);
                return;
            }
            sOpen = sTourRefused;  // close the menu to watch the tour
        }
        return;
    } else if (item == kItemMapping) {
        sMapPage = true;
        sMapSelected = 0;
        return;
    }
    save_settings();
}

// Mapping page input: D-Pad chooses a row, A starts capturing a new control (or resets / goes back), B
// returns to the menu.
void update_map_page(bool a, bool b, const bool pressed[]) {
    if (b) {
        sMapPage = false;
    } else if (pressed[SDL_GAMEPAD_BUTTON_DPAD_UP]) {
        sMapSelected = (sMapSelected + kRowCount - 1) % kRowCount;
    } else if (pressed[SDL_GAMEPAD_BUTTON_DPAD_DOWN]) {
        sMapSelected = (sMapSelected + 1) % kRowCount;
    } else if (a) {
        if (sMapSelected == kRowBack) {
            sMapPage = false;
        } else if (sMapSelected == kRowReset) {
            std::memcpy(sSources, sDefaults, sizeof(sSources));
            sCustom = false;
            sLoadedCustom = false;
            apply_sources();
            save_settings();
            std::printf("[sfa-nx] button mapping: reset to defaults\n");
        } else if (sMapPad != nullptr) {
            sCapture = sMapSelected;
            sCaptureArmed = false;
        }
    }
}

// The shader pack offer's input. Asking: Up/Down pick Download / Not now / Don't ask again. Working: the
// updater checks (shaders only) and the download starts by itself once it reports a pack; nothing to press.
// Done: after a download A restarts (the pack is installed at start), B closes; otherwise A or B close.
void update_offer(bool a, bool b, const bool* pressed) {
    int percent = 0;
    char tag[32];
    const int state = sfaUpdaterState(&percent, tag, sizeof(tag));
    if (sOffer == 1) {
        if (pressed[SDL_GAMEPAD_BUTTON_DPAD_UP]) {
            sOfferRow = (sOfferRow + 2) % 3;
        } else if (pressed[SDL_GAMEPAD_BUTTON_DPAD_DOWN]) {
            sOfferRow = (sOfferRow + 1) % 3;
        } else if (b) {
            sOffer = 0;
        } else if (a && sOfferRow == 0) {
            sOffer = 2;
            sOfferDownloadStarted = false;
            std::printf("[sfa-nx] shader pack offer: download\n");
            sfaUpdaterOfferShaders();
        } else if (a) {
            std::printf("[sfa-nx] shader pack offer: %s\n", sOfferRow == 2 ? "don't ask again" : "not now");
            if (sOfferRow == 2) {
                sShaderOffer = false;
                save_settings();
            }
            sOffer = 0;
        }
        return;
    }
    if (sOffer == 2) {
        // Updater states (updater_switch.cpp): 2 up to date, 3 available, 5 downloaded, 6 failed.
        if (state == 3 && !sOfferDownloadStarted) {
            sOfferDownloadStarted = true;
            sfaUpdaterActivate();  // download
        } else if (state == 2 || state == 5 || state == 6) {
            sOffer = 3;
            std::printf("[sfa-nx] shader pack offer: updater state %d\n", state);
            sOfferRow = 0;
        }
        return;
    }
    if (state == 5 && a) {
        save_settings();
        sfaUpdaterActivate();  // restart into the same NRO; the next start installs the pack
    } else if (a || b) {
        sOffer = 0;
    }
}

// ---- Extra buttons in play (menu closed): L, the stick presses, and the D-Pad while D-Pad Spells is open ----
// Game side: player.c (fast run, quick turn), camera DLL 66 (free camera, the swing behind Fox), dlls/engine/0
// (the staff spell list and putting a spell on Y), dlls/engine/49 via gameloop_main.c (minimap hidden).
extern "C" int sfaSpellPadList(short* ids, char (*names)[48], int max, int* yIndex);  // 0.c; 0 when not usable
extern "C" void sfaSpellPadPick(int index);                                         // 0.c: that spell on Y
extern "C" int sfaTrickyPadState(int* usable);  // 0.c: Tricky's learned commands by direction, 0 when not usable
extern "C" void sfaTrickyPadCommand(int dir);   // 0.c: give that direction's command to Tricky
extern "C" void sfaCameraSnapBehind(int frames);                                    // camera DLL 66
extern "C" void sfaCameraResetFree(int frames, int heightFrames);                   // camera DLL 66: stock view, free camera stays on
extern "C" int sfaCMenuBusy(void);  // 0.c: the C-menu (item menu) is open, opening or closing
extern "C" int sfaPlayFree(void);   // 0.c: free play (not paused, no cut scene, no view finder)
extern "C" void fhHudPush(int anchor);  // port/src/fh_hud_aspect.c (anchors below match fh_hud_aspect.h)
constexpr int kFhHudLeft = 1, kFhHudBottom = 0x20;  // FH_HUD_LEFT, FH_HUD_BOTTOM
extern "C" void fhHudPop(void);
extern "C" float fhHudMapX(float x);
extern "C" float fhHudMapY(float y);

constexpr Uint64 kTapMs = 200;    // an L press shorter than this is a tap (quick turn), longer a hold (fast run)
constexpr int kSpellMax = 8;      // the C-menu's staff table has 7 rows, one hidden by its upgrade
bool sRunBoost = false;           // fast run active this frame (sfaRunBoost)
int sTurnPending = 0;             // frames a quick turn request waits for the game to take it
Uint64 sLDownMs = 0;              // when L went down, 0 while up
bool sFreeCamOn = false;
float sFreeCamX = 0.0f, sFreeCamY = 0.0f;  // right stick, -1..1, after the dead zone
unsigned sFrameNo = 0;            // counts sfaSwitchMenuFrame calls
unsigned sNormalCamFrame = 0;     // last frame the normal camera ran (sfaFreeCamTick); the free camera needs it
bool sSpellOpen = false;
int sSpellPage = 0;               // 0: Boost / Quake / Freeze / Fire, 1: Disguise / Portal
bool sSpellTwoPages = false;      // spells on both pages: R flips between them
bool sSpellTricky = false;        // the panel shows Tricky's commands (the second L3 press) instead of the spells
int sTrickyOwned = 0;             // Tricky's learned commands by D-Pad direction (bit d), 0 while he is not usable
int sTrickyUsable = 0;            // the ones he can do right now (the others are drawn grey)
// Tricky's page, by D-Pad direction (Up, Right, Down, Left): Find, Call, Flame, Stay.
// The game's Play Ball command is left out (dlls/engine/0 sfaTrickyPadState).
const char* const kTrickyShort[4] = {"Find", "Call", "Flame", "Stay"};
int sSpellCount = 0;
int sSpellY = -1;                 // the spell that is on Y, as an index into sSpellNames, or -1
char sSpellNames[kSpellMax][48];
short sSpellRows[kSpellMax];      // each listed spell's gCMenuStaffAbilities row (0.c), for its short name
// Short names drawn on the panel, by staff row: Fire Blaster, Freeze Blast, Disguise, Ground Quake, Super Ground
// Quake, Open Portal, Staff Booster (translated through tr()).
const char* const kSpellShort[7] = {"Fire", "Freeze", "Disguise", "Quake", "Quake", "Portal", "Boost"};
// Where each spell sits, by staff row: the D-Pad direction (0 Up, 1 Right, 2 Down, 3 Left) and the pages it is on
// (bit 0 page 1, bit 1 page 2). Page 1 is Boost up, Freeze right, Quake down, Fire left; page 2 is Portal up,
// Freeze right, Disguise down, Fire left (Fire and Freeze stay on both).
const int kSpellDir[7] = {3, 1, 2, 2, 2, 0, 0};
const int kSpellPages[7] = {3, 3, 2, 1, 1, 2, 1};
unsigned sRStickFrame = 0;        // last frame the right stick was pushed (it opens / steers the C-menu)
// L Stick Cycle (Free Camera: Always): what the D-Pad does, stepped by the L Stick press and kept until the next.
enum { kPadMap, kPadSpells, kPadSpells2, kPadTricky, kPadItems, kPadModeCount };
int sPadMode = kPadMap;
const char* const kPadModeNames[kPadModeCount] = {"Map", "Spells", "Spells", "Tricky", "Items"};
Uint64 sPadToastMs = 0;           // when the mode last changed: its name shows for a moment (draw_pad_toast)
bool sItemPad = false;            // Items mode in free play: the D-Pad is sent to the game as the C-Stick
s8 sItemStickX = 0, sItemStickY = 0;  // that C-Stick value (GameCube units, up positive), 0 with no D-Pad held
bool sPlayPrev[SDL_GAMEPAD_BUTTON_COUNT];  // raw button state last frame (the menu's copy gets stick presses)
u32 sStripBits = 0;                 // GameCube bits taken out of port 1 while a mode uses their buttons
bool sStripStick = false;          // C-Stick zeroed (free camera)

// True when a GameCube button is bound to this Switch button in Button Mapping: the feature on it then stays off
// so a remapped game button keeps working.
bool bound_to_game(int sdlButton) {
    for (int i = 0; i < PAD_BUTTON_COUNT; ++i) {
        if (sSources[i] == sdlButton) {
            return true;
        }
    }
    return false;
}

// The GameCube bits bound to one Switch button (for the R page flip of D-Pad Spells).
u32 bits_bound_to(int sdlButton) {
    u32 bits = 0;
    for (int i = 0; i < PAD_BUTTON_COUNT; ++i) {
        if (sSources[i] == sdlButton) {
            bits |= kGc[i].bit;
        }
    }
    return bits;
}

float stick_axis(SDL_Gamepad* pad, SDL_GamepadAxis axis) {
    // -1..1 with a 0.15 dead zone, rescaled so the motion starts at 0 just past it
    const float v = SDL_GetGamepadAxis(pad, axis) / 32767.0f;
    const float a = std::fabs(v);
    return a < 0.15f ? 0.0f : (v < 0 ? -1.0f : 1.0f) * std::fmin(1.0f, (a - 0.15f) / 0.85f);
}

// L Stick Cycle: a mode is in the cycle (its row is on; Items always), and it has something to show right now.
bool pad_mode_enabled(int m) {
    return m == kPadMap ? sCycleMap : m == kPadTricky ? sCycleTricky : m == kPadItems ? true : sCycleSpells;
}
bool pad_mode_usable(int m) {
    return m == kPadSpells ? sSpellCount > 0 : m == kPadSpells2 ? sSpellTwoPages : m == kPadTricky ? sTrickyOwned != 0
                                                                                                    : true;
}

// The listed spell (index into sSpellRows) on this page and D-Pad direction, or -1.
int spell_at(int page, int dir) {
    for (int i = 0; i < sSpellCount; ++i) {
        const int row = sSpellRows[i];
        if (row >= 0 && row < 7 && (kSpellPages[row] >> page & 1) && kSpellDir[row] == dir) {
            return i;
        }
    }
    return -1;
}

// True when this page is worth showing: page 1 has any of Fox's spells; page 2 needs one only it has (Disguise
// or Portal), as Fire and Freeze alone would repeat page 1.
bool spell_page_has(int page) {
    for (int i = 0; i < sSpellCount; ++i) {
        const int row = sSpellRows[i];
        if (row >= 0 && row < 7 && (page == 0 ? (kSpellPages[row] & 1) != 0 : kSpellPages[row] == 2)) {
            return true;
        }
    }
    return false;
}

void update_play_buttons(SDL_Gamepad* pad, const bool down[], SDL_GamepadButton bButton) {
    bool pressed[SDL_GAMEPAD_BUTTON_COUNT];
    for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; ++i) {
        pressed[i] = down[i] && !sPlayPrev[i];
        sPlayPrev[i] = down[i];
    }
    // L: a tap turns Fox round, a hold runs faster. With only one of the two on, it acts at once.
    const bool lFree = !bound_to_game(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER);
    const bool run = lFree && sFastRun > 0;
    const bool turn = lFree && sQuickTurn;
    const Uint64 now = SDL_GetTicks();
    if (sTurnPending > 0) {
        --sTurnPending;  // the game takes it on its next frame on foot; dropped after a few frames (in the air)
    }
    if (down[SDL_GAMEPAD_BUTTON_LEFT_SHOULDER]) {
        if (sLDownMs == 0) {
            sLDownMs = now;
            if (turn && !run) {
                sTurnPending = 6;
            }
        }
        sRunBoost = run && (!turn || now - sLDownMs >= kTapMs);
    } else {
        if (sLDownMs != 0 && turn && run && now - sLDownMs < kTapMs) {
            sTurnPending = 6;
        }
        sLDownMs = 0;
        sRunBoost = false;
    }

    // Free camera: right stick press on / off, B off too. Only while the normal follow camera runs (it calls
    // sfaFreeCamTick); any other camera (talking, aiming, first person, vehicles, cut scenes) ends it.
    ++sFrameNo;
    const bool camUsable = sFrameNo - sNormalCamFrame <= 2;
    const bool camFree = sFreeCamera > 0 && !bound_to_game(SDL_GAMEPAD_BUTTON_RIGHT_STICK);
    // Free Camera: Always: on whenever the normal camera runs, nothing turns it off (the R Stick press resets
    // the view instead); the L Stick press steps the L Stick Cycle (below), as it opens D-Pad Spells otherwise.
    const bool camAlways = camFree && sFreeCamera == 2;
    // A right stick press that comes with a push of the stick, or while the C-menu is up, belongs to the C-menu:
    // it does not start the free camera (pushed this frame or in the last 15 frames, about a quarter second).
    if (!sFreeCamOn && (std::fabs(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX)) > 0.3f * 32767.0f ||
                        std::fabs(SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTY)) > 0.3f * 32767.0f)) {
        sRStickFrame = sFrameNo;
    }
    const bool cMenuInUse = sfaCMenuBusy() != 0 || sFrameNo - sRStickFrame <= 15;
    if (camAlways) {
        sFreeCamOn = camUsable;
        // The right stick press puts the camera back to the stock view behind Fox (a third of a second's swing,
        // the height eased back by the game over a second); the free camera stays on (66.c sfaCameraResetFree).
        if (sFreeCamOn && pressed[SDL_GAMEPAD_BUTTON_RIGHT_STICK]) {
            sfaCameraResetFree(20, 60);
        }
    } else if (sFreeCamOn && (!camFree || !camUsable)) {
        sFreeCamOn = false;
    } else if (pressed[SDL_GAMEPAD_BUTTON_RIGHT_STICK] && camFree) {
        if (sFreeCamOn) {
            sFreeCamOn = false;
            sfaCameraSnapBehind(20);  // eases back behind Fox
        } else if (camUsable && !cMenuInUse) {
            sFreeCamOn = true;
        }
    } else if (sFreeCamOn && pressed[bButton]) {
        sFreeCamOn = false;
        sfaCameraSnapBehind(20);
    }
    // Invert Free Camera X / Y flip the stick here, so the camera (DLL 66) gets the values it should act on
    sFreeCamX = sFreeCamOn ? stick_axis(pad, SDL_GAMEPAD_AXIS_RIGHTX) * (sFreeCamInvertX ? -1.0f : 1.0f) : 0.0f;
    sFreeCamY = sFreeCamOn ? stick_axis(pad, SDL_GAMEPAD_AXIS_RIGHTY) * (sFreeCamInvertY ? -1.0f : 1.0f) : 0.0f;

    // D-Pad Spells: the left stick press opens the panel on the spells, a second press shows Tricky's commands
    // (when he is with Fox), the next closes it; B closes it. On the spells Up / Right / Down / Left put that spell
    // on Y and R shows the second page; on Tricky's page they give him that command at once. The lists come from
    // the game every frame (only what Fox has; empty while the game is paused, in a cut scene or the C-menu is open).
    sSpellCount = sfaSpellPadList(sSpellRows, sSpellNames, kSpellMax, &sSpellY);
    sTrickyOwned = sfaTrickyPadState(&sTrickyUsable);
    const bool padFree = sSpellPad && !bound_to_game(SDL_GAMEPAD_BUTTON_LEFT_STICK);
    const bool has0 = spell_page_has(0), has1 = spell_page_has(1);
    sSpellTwoPages = has0 && has1;
    bool padInput = false;  // the open panel takes this frame's D-Pad presses
    sItemPad = false;
    if (camAlways) {
        // L Stick Cycle: the L Stick press steps to the next mode that is on and has something to show (Items
        // always does, so the search ends); the mode stays until the next press. A mode with nothing to show
        // right now (no spells yet, Tricky away, a cut scene) leaves the D-Pad to the game until it has again.
        if (!pad_mode_enabled(sPadMode)) {
            sPadMode = sCycleMap ? kPadMap : kPadItems;
        }
        if (pressed[SDL_GAMEPAD_BUTTON_LEFT_STICK] && !bound_to_game(SDL_GAMEPAD_BUTTON_LEFT_STICK)) {
            int m = sPadMode;
            do {
                m = (m + 1) % kPadModeCount;
            } while (!pad_mode_enabled(m) || !pad_mode_usable(m));
            sPadMode = m;
            sPadToastMs = SDL_GetTicks();
            std::printf("[sfa-nx] l stick cycle: d-pad %s%s\n", kPadModeNames[m], m == kPadSpells2 ? " 2" : "");
        }
        const int mode = sPadMode == kPadSpells2 && !sSpellTwoPages ? kPadSpells : sPadMode;
        sSpellTricky = mode == kPadTricky;
        sSpellOpen = sSpellTricky ? sTrickyOwned != 0 : (mode == kPadSpells || mode == kPadSpells2) && sSpellCount > 0;
        if (!sSpellTricky) {
            sSpellPage = mode == kPadSpells2 ? 1 : (has0 ? 0 : 1);
        }
        padInput = sSpellOpen;
        // Items: the D-Pad is the C-Stick (opens the C-menu, then steers it as the right stick does with the
        // other Free Camera settings); only in free play, so the D-Pad keeps working in the game's own menus.
        sItemPad = mode == kPadItems && sfaPlayFree() != 0;
        sItemStickX = sItemStickY = 0;
        if (sItemPad) {
            sItemStickX = static_cast<s8>((down[SDL_GAMEPAD_BUTTON_DPAD_RIGHT] ? 100 : 0) -
                                          (down[SDL_GAMEPAD_BUTTON_DPAD_LEFT] ? 100 : 0));
            sItemStickY = static_cast<s8>((down[SDL_GAMEPAD_BUTTON_DPAD_UP] ? 100 : 0) -
                                          (down[SDL_GAMEPAD_BUTTON_DPAD_DOWN] ? 100 : 0));
        }
    } else if (sSpellOpen && (!padFree || (sSpellTricky ? sTrickyOwned == 0 : sSpellCount == 0))) {
        sSpellOpen = false;
    } else if (pressed[SDL_GAMEPAD_BUTTON_LEFT_STICK] && padFree) {
        if (!sSpellOpen) {
            // opens on the spells, or straight on Tricky when Fox has no spell yet
            sSpellOpen = sSpellCount > 0 || sTrickyOwned != 0;
            sSpellTricky = sSpellCount == 0;
        } else if (!sSpellTricky && sTrickyOwned != 0) {
            sSpellTricky = true;
        } else {
            sSpellOpen = false;
        }
        sSpellPage = has0 ? 0 : 1;
    } else if (sSpellOpen && pressed[bButton]) {
        sSpellOpen = false;
    } else if (sSpellOpen) {
        padInput = true;
    }
    if (padInput) {
        static const SDL_GamepadButton kDir[4] = {SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
                                                  SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_LEFT};
        if (sSpellTricky) {
            for (int d = 0; d < 4; ++d) {
                if (pressed[kDir[d]] && (sTrickyOwned >> d & 1)) {
                    sfaTrickyPadCommand(d);  // a greyed one gets the game's "no" sound there
                }
            }
        } else {
            if (!(sSpellPage == 0 ? has0 : has1)) {
                sSpellPage = has0 ? 0 : 1;  // the page in view always has a spell
            } else if (sSpellTwoPages && !camAlways && pressed[SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER]) {
                sSpellPage ^= 1;  // with the L Stick Cycle, page 2 is its own step instead
            }
            for (int d = 0; d < 4; ++d) {
                const int at = spell_at(sSpellPage, d);
                if (pressed[kDir[d]] && at >= 0) {
                    sfaSpellPadPick(at);
                }
            }
        }
    }

    // What the PADRead filter takes out of port 1 next frame, so the game does not also act on these presses.
    sStripBits = 0;
    if ((sFreeCamOn || sSpellOpen) && !camAlways) {
        sStripBits |= PAD_BUTTON_B;  // B closes the mode instead of its game action (nothing closes with Always)
    }
    if (sSpellOpen || sItemPad) {
        // the D-Pad picks spells or steers the C-menu (the minimap would change view / zoom), R flips the page
        sStripBits |= PAD_BUTTON_UP | PAD_BUTTON_DOWN | PAD_BUTTON_LEFT | PAD_BUTTON_RIGHT;
        if (sSpellOpen && sSpellTwoPages && !sSpellTricky && !camAlways) {
            sStripBits |= bits_bound_to(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);
        }
    }
    sStripStick = sFreeCamOn;  // the right stick moves the camera, not the C-menu
}

// Menu input, read straight from SDL every frame (the game's own pad input is blanked while the menu is
// open). - toggles the menu; while a capture runs, all input goes to the capture.
void update_input() {
    SDL_Gamepad* pad = first_gamepad();
    if (pad == nullptr) {
        return;
    }
    bool down[SDL_GAMEPAD_BUTTON_COUNT];
    bool pressed[SDL_GAMEPAD_BUTTON_COUNT];
    for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; ++b) {
        down[b] = SDL_GetGamepadButton(pad, static_cast<SDL_GamepadButton>(b));
        pressed[b] = down[b] && !sPrevDown[b];
        sPrevDown[b] = down[b];
    }
    if (sOpen && sCapture >= 0) {
        update_capture(sMapPad != nullptr ? sMapPad : pad, down, pressed);
        return;
    }
    {
        // The left stick works like the D-Pad: a push past half way counts as one press of that direction,
        // and the stick must come back under 0.3 before that direction fires again (no repeat, like the
        // D-Pad). Added after the capture above so a remap never records the stick as a D-Pad button.
        static bool sStickHeld[4];  // up, down, left, right
        static const SDL_GamepadButton kDir[4] = {SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN,
                                                  SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT};
        const float x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX) / 32767.0f;
        const float y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY) / 32767.0f;  // down is positive
        const float push[4] = {-y, y, -x, x};
        // Only the stronger axis counts, so a diagonal push does not move and change a value at once.
        const bool vertical = std::fabs(y) >= std::fabs(x);
        for (int d = 0; d < 4; ++d) {
            const bool onAxis = (d < 2) == vertical;
            if (sStickHeld[d]) {
                sStickHeld[d] = push[d] > 0.3f;
            } else if (onAxis && push[d] > 0.5f) {
                sStickHeld[d] = true;
                pressed[kDir[d]] = true;
            }
        }
    }
    // A and B by the letters printed on the buttons, whatever position SDL gives them.
    const SDL_GamepadButton a = button_labelled(pad, SDL_GAMEPAD_BUTTON_LABEL_A, SDL_GAMEPAD_BUTTON_EAST);
    const SDL_GamepadButton b = button_labelled(pad, SDL_GAMEPAD_BUTTON_LABEL_B, SDL_GAMEPAD_BUTTON_SOUTH);

    if (sOffer != 0) {
        update_offer(pressed[a], pressed[b], pressed);
        return;
    }
    if (pressed[SDL_GAMEPAD_BUTTON_BACK]) {
        sOpen = !sOpen;
        sRunBoost = false;  // L is menu input while the menu is open
        sLDownMs = 0;
        sTab = kTabHome;  // the menu always opens on the list of pages
        sSelected = 0;
        sMapPage = false;
        return;
    }
    if (!sOpen) {
        update_play_buttons(pad, down, b);
        return;
    }
    if (sMapPage) {
        update_map_page(pressed[a], pressed[b], pressed);
        return;
    }
    int count = 0;
    int tabs[kTabCount];
    const int tabCount = visible_tabs(tabs);
    int tabAt = 0;  // sTab's place among the shown pages (tabCount on the list or if it is no longer shown)
    while (tabAt < tabCount && tabs[tabAt] != sTab) {
        ++tabAt;
    }
    if (sTab != kTabHome && tabAt == tabCount) {
        sTab = kTabHome;
        sSelected = 0;
    }
    const int* items = tab_items(sTab, &count);
    // The Mods page loses rows when a mod is turned off: keep the cursor on a row.
    sSelected = sSelected < count ? sSelected : count - 1;
    const int item = items[sSelected];
    if (pressed[b] || (pressed[a] && item == kItemClose)) {
        // B, or A on Close / Back: a page goes back to the list, on the row of the page it left; the list
        // closes the menu.
        if (sTab == kTabHome) {
            sOpen = false;
        } else {
            const int left = kItemTabBase + sTab;
            sTab = kTabHome;
            const int* list = tab_items(kTabHome, &count);
            sSelected = 0;
            while (sSelected < count - 1 && list[sSelected] != left) {
                ++sSelected;
            }
        }
    } else if (sTab != kTabHome && tabCount > 1 &&  // L / R step to the previous / next shown page
               (pressed[SDL_GAMEPAD_BUTTON_LEFT_SHOULDER] || pressed[SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER])) {
        sTab = tabs[(tabAt + (pressed[SDL_GAMEPAD_BUTTON_LEFT_SHOULDER] ? tabCount - 1 : 1)) % tabCount];
        sSelected = 0;
    } else if (pressed[SDL_GAMEPAD_BUTTON_DPAD_UP]) {
        sSelected = (sSelected + count - 1) % count;
    } else if (pressed[SDL_GAMEPAD_BUTTON_DPAD_DOWN]) {
        sSelected = (sSelected + 1) % count;
    } else if (pressed[a] && is_tab_row(item)) {
        sTab = item - kItemTabBase;  // enter that page
        sSelected = 0;
    } else if (pressed[a] || pressed[SDL_GAMEPAD_BUTTON_DPAD_LEFT] || pressed[SDL_GAMEPAD_BUTTON_DPAD_RIGHT]) {
        if (is_tab_row(item) || item == kItemClose) {
            // Left / Right do nothing on the list's rows or on Close / Back (A is handled above)
        } else if (is_mod_row(item)) {
            // A, Left or Right flip the row: the mod's on/off (at next start) or one of its toggles (at once).
            const int mod = (item - kItemModBase) / kModRowStride;
            const int row = (item - kItemModBase) % kModRowStride;
            if (row == 0) {
                sfaModsSetEnabled(mod, !sfaModsEnabled(mod));
            } else {
                sfaModsSetToggle(mod, row - 1, !sfaModsToggleValue(mod, row - 1));
            }
        } else if (item == kItemRestart) {
            if (pressed[a]) {
                save_settings();  // already saved on each change; again in case, before the process ends
                sfaRelaunch();
            }
        } else if (item == kItemUpdate) {
            if (pressed[a]) {
                sfaUpdaterActivate();
            }
        } else if (item == kItemTour) {
            // A: start / resume / stop; Left/Right: previous / next route (restarts from warp 0)
            toggle(item, pressed[a] ? 0 : pressed[SDL_GAMEPAD_BUTTON_DPAD_LEFT] ? -1 : 1);
        } else if (item != kItemMapping || pressed[a]) {
            toggle(item, pressed[SDL_GAMEPAD_BUTTON_DPAD_LEFT] ? -1 : 1);
        }
    }
}

// Counts presented frames and updates the FPS value every half second.
void update_fps() {
    const Uint64 now = SDL_GetTicksNS();
    if (sFpsStartNs == 0) {
        sFpsStartNs = now;
    }
    ++sFpsFrames;
    if (now - sFpsStartNs >= SDL_NS_PER_SECOND / 2) {
        sFps = static_cast<float>(sFpsFrames) * 1e9f / static_cast<float>(now - sFpsStartNs);
        sFpsFrames = 0;
        sFpsStartNs = now;
    }
}

// FPS counter at the top centre of the screen, text only (no box; a dark drop shadow keeps it readable on
// bright scenes). With the small profiler on, the same line also shows "PROF" and the sampler count since the
// last profile dump (it keeps rising, so you can see it runs); with only the small profiler on (FPS off), the
// line holds just that tag.
void draw_fps(bool fps, bool prof) {
    char text[64];
    unsigned long long samples = 0;
    if (prof) {
        double avg[4], mx[4];
        sfaProfSections(avg, mx, &samples);  // only the frame count is used here
    }
    if (fps && prof) {
        std::snprintf(text, sizeof(text), "%.0f FPS  PROF %llu", sFps, samples);
    } else if (prof) {
        std::snprintf(text, sizeof(text), "PROF %llu", samples);
    } else {
        std::snprintf(text, sizeof(text), "%.0f FPS", sFps);
    }
    ImDrawList* list = ImGui::GetForegroundDrawList();
    const float size = 28.0f;
    const ImVec2 extent = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
    const ImVec2 pos((ImGui::GetIO().DisplaySize.x - extent.x) * 0.5f, 12.0f);  // centred on the screen width
    list->AddText(ImGui::GetFont(), size, ImVec2(pos.x + 2, pos.y + 2), IM_COL32(0, 0, 0, 200), text);  // shadow
    list->AddText(ImGui::GetFont(), size, pos, IM_COL32(255, 255, 255, 255), text);
}

// Profiler overlay under the FPS counter: frame phases over the last half second, avg / max in ms.
void draw_profiler(float top) {
    double avg[4], mx[4];
    unsigned long long samples = 0;
    sfaProfSections(avg, mx, &samples);
    static const char* const names[4] = {"game", "present", "wait", "acquire"};
    char lines[6][64];
    std::snprintf(lines[0], sizeof(lines[0]), "PROFILER  %llu samples", samples);
    for (int i = 0; i < 4; ++i) {
        std::snprintf(lines[i + 1], sizeof(lines[i + 1]), "%-8s %5.1f  max %5.1f ms", names[i], avg[i], mx[i]);
    }
    std::snprintf(lines[5], sizeof(lines[5]), "frame    %5.1f ms", avg[0] + avg[1] + avg[2] + avg[3]);
    ImDrawList* list = ImGui::GetForegroundDrawList();
    const float size = 22.0f;
    const ImVec2 pos(16.0f, top);
    float width = 0.0f;
    for (const auto& line : lines) {
        const float w = ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0.0f, line).x;
        width = w > width ? w : width;
    }
    list->AddRectFilled(ImVec2(pos.x - 6, pos.y - 3), ImVec2(pos.x + width + 6, pos.y + size * 6 + 3),
                        IM_COL32(0, 0, 0, 150), 6.0f);
    for (int i = 0; i < 6; ++i) {
        list->AddText(ImGui::GetFont(), size, ImVec2(pos.x, pos.y + size * i),
                      i == 0 ? IM_COL32(255, 205, 64, 255) : IM_COL32(255, 255, 255, 255), lines[i]);
    }
}

// ---- menu look ------------------------------------------------------------------------------------------
// The menu copies the game's own front-end panels (its GAME SELECT screen): a riveted grey metal frame with
// the title on a raised plate in the top bar, a translucent green screen with faint scanlines, white Title
// Case text with a soft drop shadow, values right-aligned, a blue bar across the selected row, and round
// red B / green A button prompts at the bottom of the screen. It is drawn straight into ImGui's foreground
// draw list (no ImGui widgets), sized from the screen height so it looks the same docked and handheld.

// One line of the panel: a selectable row (label left, value right), or a smaller read-only info line.
struct PanelRow {
    const char* label = "";
    char value[64] = "";
    bool selected = false;
    bool gapBefore = false;  // an empty line above (the game sets "Exit To Desktop" apart the same way)
    bool info = false;       // small read-only text (the mapping page's stick and button readouts)
    bool pinned = false;     // kept at the bottom of the screen and never scrolled (Restart / Close); list last
    ImU32 valueColor = IM_COL32(255, 255, 255, 255);
};

// A footer prompt: a round button with its letter, then the action ("-Back"); action may be empty.
struct PanelHint {
    const char* button;
    ImU32 color;
    const char* action;
};

constexpr int kMaxPanelRows = 24;
constexpr ImU32 kTextWhite = IM_COL32(255, 255, 255, 255);
constexpr ImU32 kTextShadow = IM_COL32(0, 25, 0, 170);
constexpr ImU32 kInfoText = IM_COL32(215, 255, 215, 255);
constexpr ImU32 kPressedGreen = IM_COL32(150, 255, 120, 255);
constexpr ImU32 kButtonRed = IM_COL32(205, 40, 55, 255);
constexpr ImU32 kButtonGreen = IM_COL32(60, 200, 150, 255);
constexpr ImU32 kButtonGrey = IM_COL32(120, 128, 136, 255);
// Height of the panel's parts in row heights, used to fit the panel to the screen.
constexpr float kTopBar = 1.25f;    // top metal bar with the title plate
// Bottom metal bar: the grey footer holding the button prompts, outside the green screen.
constexpr float kBottomBar = 1.3f;
constexpr float kPadRows = 0.35f;   // screen padding above the first row and below the prompts
constexpr float kGapRows = 0.8f;    // a gapBefore line
constexpr float kInfoRows = 0.8f;   // an info line

float text_width(float size, const char* text) {
    return ImGui::GetFont()->CalcTextSizeA(size, FLT_MAX, 0.0f, text).x;
}

// Text with the game's soft dark drop shadow.
void shadow_text(ImDrawList* list, float size, ImVec2 pos, ImU32 color, const char* text) {
    const float off = std::max(1.0f, size * 0.07f);
    list->AddText(ImGui::GetFont(), size, ImVec2(pos.x + off, pos.y + off), kTextShadow, text);
    list->AddText(ImGui::GetFont(), size, pos, color, text);
}

// A rivet on the frame: a dark disc with a light upper-left highlight and a dark centre.
void rivet(ImDrawList* list, ImVec2 c, float r) {
    list->AddCircleFilled(c, r, IM_COL32(40, 44, 50, 255));
    list->AddCircleFilled(ImVec2(c.x - r * 0.2f, c.y - r * 0.2f), r * 0.7f, IM_COL32(185, 192, 200, 255));
    list->AddCircleFilled(c, r * 0.38f, IM_COL32(90, 96, 104, 255));
}

// A green indicator light centred at (x, y), like the ones on the game's frame, with a soft glow.
void indicator(ImDrawList* list, float x, float y, float w, float h) {
    list->AddRectFilled(ImVec2(x - w * 0.7f, y - h * 1.6f), ImVec2(x + w * 0.7f, y + h * 1.6f), IM_COL32(90, 255, 110, 45),
                        h * 1.6f);
    list->AddRectFilled(ImVec2(x - w * 0.5f, y - h * 0.5f), ImVec2(x + w * 0.5f, y + h * 0.5f), IM_COL32(110, 255, 120, 255),
                        h * 0.5f);
}

// A footer button: coloured disc, dark rim, glossy highlight and the white letter.
void round_button(ImDrawList* list, ImVec2 c, float r, ImU32 color, const char* letter) {
    list->AddCircleFilled(c, r, color);
    list->AddCircle(c, r, IM_COL32(0, 0, 0, 140), 0, std::max(1.5f, r * 0.12f));
    list->AddCircle(c, r * 0.86f, IM_COL32(255, 255, 255, 90), 0, std::max(1.0f, r * 0.08f));
    list->AddCircleFilled(ImVec2(c.x - r * 0.15f, c.y - r * 0.35f), r * 0.42f, IM_COL32(255, 255, 255, 60));
    const float size = r * 1.25f;
    shadow_text(list, size, ImVec2(c.x - text_width(size, letter) * 0.5f, c.y - size * 0.5f), kTextWhite, letter);
}

// Draws the whole panel centred on the screen. title goes on the top plate, tabs (or null) on the left of the
// top bar. minUnits is the content height in rows to reserve, so tabs of different lengths keep one size.
void draw_panel(const char* title, const char* tabs, const PanelRow* rows, int rowCount, const PanelHint* hints,
                int hintCount, float minUnits) {
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    // Heights in rows: the scrolling body and the pinned group at the bottom (each with its gap lines).
    auto rowUnits = [](const PanelRow& r) { return (r.gapBefore ? kGapRows : 0.0f) + (r.info ? kInfoRows : 1.0f); };
    float bodyUnits = 0.0f;
    float pinUnits = 0.0f;
    for (int i = 0; i < rowCount; ++i) {
        (rows[i].pinned ? pinUnits : bodyUnits) += rowUnits(rows[i]);
    }
    float units = std::max(bodyUnits + pinUnits, minUnits);
    // Row height: at most 6.8% of the screen, smaller when the panel would not fit 94% of its height, but
    // never under 5%: past that the panel stops growing and the body scrolls instead.
    const float total = units + kTopBar + kBottomBar + 2.0f * kPadRows;
    const float rh = std::max(display.y * 0.05f, std::min(display.y * 0.068f, display.y * 0.94f / total));
    units = std::min(units, display.y * 0.94f / rh - kTopBar - kBottomBar - 2.0f * kPadRows);
    const float font = rh * 0.84f;  // larger text for readability (was 0.74 of the row)
    const float infoFont = font * 0.8f;
    const float titleFont = rh * 0.78f;
    const float pad = font * 0.6f;
    const float side = rh * 0.45f;

    // Fixed width (1.2x the screen height, within 94% of its width), so the panel never changes size when a
    // value gets longer (e.g. "(restart)" appearing). A row that would not fit is drawn smaller instead.
    const float inner = std::min(display.y * 1.2f, display.x * 0.94f - 2.0f * side);

    const float innerH = (units + 2.0f * kPadRows) * rh;  // green screen: the rows only
    const float w = inner + 2.0f * side;
    const float h = innerH + (kTopBar + kBottomBar) * rh;
    const ImVec2 o0((display.x - w) * 0.5f, (display.y - h) * 0.5f);
    const ImVec2 o1(o0.x + w, o0.y + h);
    const ImVec2 i0(o0.x + side, o0.y + kTopBar * rh);
    const ImVec2 i1(o1.x - side, i0.y + innerH);
    ImDrawList* list = ImGui::GetForegroundDrawList();

    // Metal frame: brushed grey gradient, dark outer outline, light inner bevel line.
    list->AddRectFilledMultiColor(o0, o1, IM_COL32(168, 174, 182, 250), IM_COL32(168, 174, 182, 250),
                                  IM_COL32(78, 83, 90, 250), IM_COL32(78, 83, 90, 250));
    list->AddRect(o0, o1, IM_COL32(22, 25, 30, 255), 0.0f, 0, 3.0f);
    list->AddRect(ImVec2(o0.x + 3, o0.y + 3), ImVec2(o1.x - 3, o1.y - 3), IM_COL32(215, 220, 228, 120), 0.0f, 0,
                  1.5f);
    // Darker grooves along the side rails and across the bars, like the frame's panel seams.
    const ImU32 groove = IM_COL32(50, 54, 60, 160);
    list->AddLine(ImVec2(o0.x + side * 0.5f, i0.y), ImVec2(o0.x + side * 0.5f, i1.y), groove, 2.0f);
    list->AddLine(ImVec2(o1.x - side * 0.5f, i0.y), ImVec2(o1.x - side * 0.5f, i1.y), groove, 2.0f);

    // Title plate on the right of the top bar, raised: lighter gradient, dark outline, title right-aligned.
    // With a tab strip on the left (now also in release builds, for the Mods tab) a long title, e.g. the
    // French one, is drawn smaller so the two never overlap.
    float titleSize = titleFont;
    if (tabs != nullptr) {
        const float room = inner - text_width(titleFont, tabs) - font * 2.0f;
        const float need = text_width(titleFont, title) + font * 1.6f;
        if (need > room && room > 0.0f) {
            titleSize = titleFont * room / need;
        }
    }
    const float plateW = text_width(titleSize, title) + font * 1.6f;
    const ImVec2 p0(o1.x - side * 0.6f - plateW, o0.y + kTopBar * rh * 0.12f);
    const ImVec2 p1(o1.x - side * 0.6f, o0.y + kTopBar * rh * 0.88f);
    list->AddRectFilledMultiColor(p0, p1, IM_COL32(200, 205, 212, 255), IM_COL32(200, 205, 212, 255),
                                  IM_COL32(110, 116, 124, 255), IM_COL32(110, 116, 124, 255));
    list->AddRect(p0, p1, IM_COL32(30, 33, 38, 255), 0.0f, 0, 2.0f);
    const float titleY = (p0.y + p1.y - titleSize) * 0.5f;
    list->AddText(ImGui::GetFont(), titleSize, ImVec2(p1.x - font * 0.8f - text_width(titleSize, title) + 2, titleY + 2),
                  IM_COL32(20, 22, 26, 220), title);
    list->AddText(ImGui::GetFont(), titleSize, ImVec2(p1.x - font * 0.8f - text_width(titleSize, title), titleY), kTextWhite,
                  title);
    const float tabsY = (p0.y + p1.y - titleFont) * 0.5f;  // the strip keeps the full size
    if (tabs != nullptr) {
        shadow_text(list, titleFont, ImVec2(i0.x + font * 0.4f, tabsY), kTextWhite, tabs);
    }

    // Green screen: translucent gradient, faint scanlines every 3 px (at 720p), recessed dark edge.
    list->AddRectFilledMultiColor(i0, i1, IM_COL32(45, 175, 75, 190), IM_COL32(45, 175, 75, 190),
                                  IM_COL32(25, 125, 50, 205), IM_COL32(25, 125, 50, 205));
    const float step = std::max(2.0f, display.y / 240.0f);
    for (float y = i0.y + step; y < i1.y; y += step) {
        list->AddLine(ImVec2(i0.x, y), ImVec2(i1.x, y), IM_COL32(0, 40, 0, 28), 1.0f);
    }
    list->AddRect(ImVec2(i0.x - 1, i0.y - 1), ImVec2(i1.x + 1, i1.y + 1), IM_COL32(18, 20, 24, 255), 0.0f, 0,
                  3.0f);

    // Rivets in the corners and indicator lights in the middle of the top and bottom edges.
    const float rr = side * 0.28f;
    for (const ImVec2 c : {ImVec2(o0.x + side * 0.5f, o0.y + side * 0.5f), ImVec2(o1.x - side * 0.5f, o0.y + side * 0.5f),
                           ImVec2(o0.x + side * 0.5f, o1.y - side * 0.5f), ImVec2(o1.x - side * 0.5f, o1.y - side * 0.5f)}) {
        rivet(list, c, rr);
    }
    indicator(list, (o0.x + o1.x) * 0.5f, o0.y + rh * 0.08f, rh * 1.4f, rh * 0.14f);
    indicator(list, (o0.x + o1.x) * 0.5f, o1.y - rh * 0.08f, rh * 1.4f, rh * 0.14f);

    // The pinned rows sit at the bottom of the screen; the body scrolls in the space above them.
    const float pinTop = i1.y - kPadRows * rh - pinUnits * rh;
    const float bodyTop = i0.y + kPadRows * rh;
    const float bodyH = pinTop - bodyTop;
    // Scroll just enough to keep the selected body row in view (kept across frames; clamped to the content).
    static float sScroll = 0.0f;
    {
        float top = 0.0f;
        for (int i = 0; i < rowCount; ++i) {
            if (rows[i].pinned) {
                continue;
            }
            top += rows[i].gapBefore ? kGapRows * rh : 0.0f;
            const float lh = rows[i].info ? kInfoRows * rh : rh;
            if (rows[i].selected) {
                sScroll = std::min(sScroll, top);
                sScroll = std::max(sScroll, top + lh - bodyH);
            }
            top += lh;
        }
        sScroll = std::clamp(sScroll, 0.0f, std::max(0.0f, bodyUnits * rh - bodyH));
    }

    // Rows: the body from the top (clipped to its area, shifted by the scroll), then the pinned group.
    float y = bodyTop - sScroll;
    bool clipped = true;
    list->PushClipRect(ImVec2(i0.x, bodyTop - kPadRows * rh), ImVec2(i1.x, pinTop), true);
    for (int i = 0; i < rowCount; ++i) {
        const PanelRow& r = rows[i];
        if (r.pinned && clipped) {
            list->PopClipRect();
            clipped = false;
            y = pinTop;
        }
        if (r.gapBefore) {
            y += kGapRows * rh;
        }
        const float lh = r.info ? kInfoRows * rh : rh;
        // Shrink this row's text when label + value would overlap in the fixed width.
        float f = r.info ? infoFont : font;
        const float need = text_width(f, r.label) + font * 1.5f + text_width(f, r.value) + 2.0f * pad;
        if (need > inner) {
            f *= (inner - 2.0f * pad - font * 1.5f) / (need - 2.0f * pad - font * 1.5f);
        }
        if (r.selected) {
            // The game's selection bar: a blue band across the whole screen width with a light top edge.
            list->AddRectFilledMultiColor(ImVec2(i0.x, y), ImVec2(i1.x, y + lh), IM_COL32(85, 180, 245, 240),
                                          IM_COL32(85, 180, 245, 240), IM_COL32(35, 120, 210, 240),
                                          IM_COL32(35, 120, 210, 240));
            list->AddLine(ImVec2(i0.x, y), ImVec2(i1.x, y), IM_COL32(170, 220, 255, 200), 1.5f);
        }
        const float ty = y + (lh - f) * 0.5f;
        shadow_text(list, f, ImVec2(i0.x + pad, ty), r.info ? kInfoText : kTextWhite, r.label);
        if (r.value[0] != '\0') {
            shadow_text(list, f, ImVec2(i1.x - pad - text_width(f, r.value), ty), r.valueColor, r.value);
        }
        y += lh;
    }
    if (clipped) {
        list->PopClipRect();
    }

    // Button prompts in the grey footer below the screen: "(B)-Back  (A)-Select".
    const float br = rh * 0.4f;
    const float cy = (i1.y + o1.y) * 0.5f;  // centred in the grey footer bar below the screen
    float x = i0.x + pad;
    for (int i = 0; i < hintCount; ++i) {
        round_button(list, ImVec2(x + br, cy), br, hints[i].color, hints[i].button);
        x += br * 2.0f + font * 0.1f;
        if (hints[i].action[0] != '\0') {
            shadow_text(list, font, ImVec2(x, cy - font * 0.5f), kTextWhite, hints[i].action);
            x += text_width(font, hints[i].action) + font * 0.8f;
        } else {
            x += font * 0.15f;
        }
    }

    // Version and build in the footer's right corner, "v1.1.0 1838": the build is the HHMM of the build stamp
    // ("Nov 22 2026 18:38:12"), the same name as this NRO's debug/SFA-NX-HHMM.elf, so bug reports name both.
    char version[32];
    std::snprintf(version, sizeof(version), "v%s %.2s%.2s", sfaUpdaterVersion(), sfa_nx_build_stamp + 12,
                  sfa_nx_build_stamp + 15);
    shadow_text(list, font, ImVec2(i1.x - pad - text_width(font, version), cy - font * 0.5f), kInfoText, version);
}

// The Updates row's text in the menu language. The fixed states are formatted here from the updater's state,
// percentage and release tag; failures show the updater's own (English) message, except "No network".
// State numbers follow updater_switch.cpp: idle, checking, up to date, available, downloading, ready, failed.
void updater_status(char* out, size_t size) {
    int percent = 0;
    char tag[32] = "";
    switch (sfaUpdaterState(&percent, tag, sizeof(tag))) {
    case 0: std::snprintf(out, size, tr("v%s  A: check"), sfaUpdaterVersion()); break;
    case 1: std::snprintf(out, size, "%s", tr("Checking...")); break;
    case 2: std::snprintf(out, size, tr("Up to date (v%s)"), sfaUpdaterVersion()); break;
    case 3: std::snprintf(out, size, tr("%s available  A: download"), tag); break;
    case 4: std::snprintf(out, size, tr("Downloading %d%%"), percent); break;
    case 5: std::snprintf(out, size, tr("%s downloaded  A: restart"), tag); break;
    default: {
        sfaUpdaterStatus(out, size);
        const char* t = tr(out);  // tr returns out itself when untranslated: copy only a translation
        if (t != out) {
            std::snprintf(out, size, "%s", t);
        }
        break;
    }
    }
}

// Appends a control name to the "Switch held" line.
void append_name(char* raw, size_t size, const char* name) {
    std::strncat(raw, name, size - std::strlen(raw) - 1);
    std::strncat(raw, "  ", size - std::strlen(raw) - 1);
}

// Button mapping page: one row per GameCube button with its Switch control (green while held, * when
// changed), Reset and Back, then live stick / trigger values and the raw Switch buttons held.
void draw_map_page() {
    PanelRow rows[kMaxPanelRows];
    int n = 0;
    if (sMapPad == nullptr) {
        rows[n].info = true;
        rows[n++].label = tr("No controller on port 1");
    }
    const u16 held = sLastStatus.err == PAD_ERR_NONE ? sLastStatus.button : 0;
    for (int i = 0; i < kRowCount; ++i) {
        PanelRow& r = rows[n++];
        r.selected = i == sMapSelected;
        if (i >= PAD_BUTTON_COUNT) {
            r.label = tr(i == kRowReset ? "Reset To Defaults" : "Back");
            r.gapBefore = i == kRowReset;
            continue;
        }
        r.label = tr(kGc[i].name);
        if (i == sCapture) {
            std::snprintf(r.value, sizeof(r.value), "%s", tr("Press a button... (- cancels)"));
        } else {
            std::snprintf(r.value, sizeof(r.value), "%s%s", tr(switch_name(sSources[i])),
                          sSources[i] != sDefaults[i] ? " *" : "");
        }
        if ((held & kGc[i].bit) != 0) {
            r.valueColor = kPressedGreen;  // lights up while the GameCube button is pressed
        }
    }
    static char stickLine[96];
    static char heldLine[96];
    const PADStatus& s = sLastStatus;
    std::snprintf(stickLine, sizeof(stickLine), "Stick %4d %4d   C-Stick %4d %4d   L %3d   R %3d", s.stickX, s.stickY,
                  s.substickX, s.substickY, s.triggerLeft, s.triggerRight);
    char raw[64] = "";
    if (SDL_Gamepad* pad = sMapPad) {
        for (int b = 0; b < SDL_GAMEPAD_BUTTON_COUNT; ++b) {
            if (SDL_GetGamepadButton(pad, static_cast<SDL_GamepadButton>(b))) {
                append_name(raw, sizeof(raw), tr(switch_name(b)));
            }
        }
        for (int t : {kTrigger + SDL_GAMEPAD_AXIS_LEFT_TRIGGER, kTrigger + SDL_GAMEPAD_AXIS_RIGHT_TRIGGER}) {
            if (trigger_down(pad, static_cast<SDL_GamepadAxis>(t - kTrigger), 0.3f)) {
                append_name(raw, sizeof(raw), switch_name(t));
            }
        }
    }
    std::snprintf(heldLine, sizeof(heldLine), tr("Switch held: %s   (* = changed)"), raw);
    rows[n].info = true;
    rows[n].gapBefore = true;
    rows[n++].label = stickLine;
    rows[n].info = true;
    rows[n++].label = heldLine;
    const PanelHint hints[] = {{"B", kButtonRed, tr("-Back")}, {"A", kButtonGreen, tr("-Remap")}};
    draw_panel(tr("BUTTON MAPPING"), nullptr, rows, n, hints, 2, 0.0f);
}

// The options menu: the current tab's rows. With the Debug tab hidden (the default) the title is the game's
// name; the tab strip (L / R) shows when there is more than one tab: MODS with a built-in mod present, and
// DEBUG in testing builds, which also title the panel "SFA-NX".
void draw_menu() {
    if (sMapPage) {
        draw_map_page();
        return;
    }
    const bool values[kItemCount] = {sShowFps, sInvertLook, sRumble, sfaProfEnabled() != 0, false,
                                     fhAIThreaded() != 0, aurora_frame_overlap(), sWholeSteps, false, false,
                                     false, false, sZcull,
                                     sTexBc1, sHdTextures, false, fhHudAspectEnabled() != 0, false, false, false, false,
                                     sShaderPack, false, sfa_log_extra() != 0,
                                     sRumbleBlur, sFreeAim, sAimSlowdown, false, sFastClimb, sWallJump, sAutoSave, false,
                                     sFreezeCrosshair, false, sQuickTurn, false, sSpellPad,
                                     sFreeCamInvertX, sFreeCamInvertY, sCycleMap, sCycleSpells, sCycleTricky, true,
                                     false,
                                     false, sHideHud, false, false, false, false};
    // Reserve the tallest shown page's height (the list and the fixed pages; the Mods page only while it is
    // open, as it can be long) plus a Restart row, so moving between pages or a Restart row appearing does
    // not resize the panel. Worked out first: tab_items reuses one buffer for the list and the Mods page.
    int shown[kTabCount];
    const int tabCount = visible_tabs(shown);
    int tallest = 0;
    for (int t = kTabHome; t < kTabCount; ++t) {
        if ((t != kTabMods || sTab == kTabMods) && (t != kTabDebug || sShowDebug)) {
            int n = 0;
            tab_items(t, &n);
            tallest = std::max(tallest, n);
        }
    }
    tallest += restart_pending() ? 0 : 1;
    PanelRow rows[kMaxPanelRows];
    int count = 0;
    const int* items = tab_items(sTab, &count);
    // The list and the pages follow the game's language (mod names stay as the mod gives them); the Debug
    // page stays English.
    auto T = [](const char* english) { return sTab != kTabDebug ? tr(english) : english; };
    // Mods tab toggle labels, indented under their mod; they must outlive draw_panel below.
    static char modLabels[kMaxPanelRows][64];
    for (int row = 0; row < count; ++row) {
        const int i = items[row];
        PanelRow& r = rows[row];
        r.selected = row == sSelected;
        if (is_mod_row(i)) {
            // "<mod name>  On / Off (restart)", then each toggle "   <label>  On / Off" while the mod is on.
            const int mod = (i - kItemModBase) / kModRowStride;
            const int sub = (i - kItemModBase) % kModRowStride;
            if (sub == 0) {
                r.label = T(sfaModsName(mod));  // translated when it is one of the built-in mods' names
                // "(restart)" until the next start, whichever way it was flipped.
                std::snprintf(r.value, sizeof(r.value), "%s%s", T(sfaModsEnabled(mod) ? "On" : "Off"),
                              sfaModsEnabled(mod) != sfaModsBootEnabled(mod) ? T("  (restart)") : "");
            } else {
                std::snprintf(modLabels[row], sizeof(modLabels[row]), "   %s", T(sfaModsToggleName(mod, sub - 1)));
                r.label = modLabels[row];
                std::snprintf(r.value, sizeof(r.value), "%s", T(sfaModsToggleValue(mod, sub - 1) ? "On" : "Off"));
            }
            continue;
        }
        if (is_tab_row(i)) {
            r.label = T(kTabNames[i - kItemTabBase]);  // a page's name on the list
            continue;
        }
        // Close ends the list; on a page the same row is "Back" (to the list).
        r.label = T(i == kItemClose && sTab != kTabHome ? "Back" : kItemLabels[i]);
        // Restart / Close set apart at the bottom, like the game's "Exit To Desktop" (one gap above both).
        r.gapBefore = i == kItemRestart || (i == kItemClose && (row == 0 || items[row - 1] != kItemRestart));
        r.pinned = i == kItemRestart || i == kItemClose;  // fixed to the bottom, never scrolled
        char* v = r.value;
        const size_t vs = sizeof(r.value);
        if (i == kItemClose) {
            // no value
        } else if (i == kItemRestart) {
            std::snprintf(v, vs, "%s", T("Applies the changes"));
        } else if (i == kItemMapping) {
            std::snprintf(v, vs, "%s", sCustom ? T("Custom") : "");
        } else if (i == kItemProfiler) {
            // Three states: Off, On (full phase box), Small (just "PROF <samples>" by the FPS counter).
            std::snprintf(v, vs, "< %s >", !sfaProfEnabled() ? "Off" : sProfCompact ? "Small" : "On");
        } else if (i == kItemThreads) {
            std::snprintf(v, vs, "< %s >", melee_nx_perf_affinity_name(melee_nx_perf_affinity()));
        } else if (i == kItemFrameStep) {
            std::snprintf(v, vs, "%s", sWholeSteps ? "Whole frames" : "Measured");
        } else if (i == kItemPacing) {
            std::snprintf(v, vs, "%s", sVsyncPace ? "Display vsync" : "Timer");
        } else if (i == kItemRenderer) {
            std::snprintf(v, vs, "%s", aurora_direct_renderer() ? "Direct" : "Dawn");
        } else if (i == kItemTour) {
            if (sfaShaderTourActive()) {
                sfaShaderTourStatus(v, vs);
            } else if (sTourRefused) {
                std::snprintf(v, vs, "Load a save first");
            } else if (sfaShaderTourResumeWarp() > 0) {
                std::snprintf(v, vs, "< Route %d > resume at warp %d", sfaShaderTourRoute(), sfaShaderTourResumeWarp());
            } else {
                std::snprintf(v, vs, "< Route %d > start", sfaShaderTourRoute());
            }
        } else if (i == kItemGpuClock) {
            // External: a clock tool had the GPU above stock at start, so the setting is not applied.
            std::snprintf(v, vs, "%s", sExternalClock ? "External" : sGpuBoost ? "460 MHz (handheld)" : "System");
        } else if (i == kItemCompression) {
            static const char* const kNames[3] = {"Off", "Colour", "Colour + depth"};
            std::snprintf(v, vs, "< %s >%s", kNames[sCompression], sCompression != sBootCompression ? "  (restart)" : "");
        } else if (i == kItemZcull || i == kItemTexBc1 || i == kItemHdTextures) {
            const bool pending = i == kItemZcull    ? sZcull != sBootZcull
                                 : i == kItemTexBc1 ? sTexBc1 != sBootTexBc1
                                                    : sHdTextures != sBootHdTextures;
            std::snprintf(v, vs, "%s%s", T(values[i] ? "On" : "Off"), pending ? T("  (restart)") : "");
        } else if (i == kItemDockedRes) {
            std::snprintf(v, vs, "< %s >", kDockedResNames[sDockedRes]);
        } else if (i == kItemHudAspect) {
            std::snprintf(v, vs, "%s", T(fhHudAspectEnabled() ? "Corrected" : "Stretched"));
        } else if (i == kItemLanguage) {
            // Only the PAL disc carries the other languages; other discs always run in their own.
            if (sfaDiscIsPal()) {
                std::snprintf(v, vs, "< %s >%s", kLanguageNames[sLanguage], sLanguage != sBootLanguage ? T("  (restart)") : "");
            } else {
                std::snprintf(v, vs, "%s", T("PAL disc only"));
            }
        } else if (i == kItemShaderPack) {
            // "v2026112201  On", "Not installed", or a download waiting for the next start.
            const bool pending = sShaderPack != sBootShaderPack;
            if (sfaShaderDbPending()) {
                std::snprintf(v, vs, "%s", T("New pack at next start"));
            } else if (sfaShaderDbVersion() == 0) {
                std::snprintf(v, vs, "%s", T("Not installed"));
            } else {
                std::snprintf(v, vs, "v%u  %s%s", sfaShaderDbVersion(), T(sShaderPack ? "On" : "Off"),
                              pending ? T("  (restart)") : "");
            }
        } else if (i == kItemUpdate) {
            updater_status(v, vs < 40 ? vs : 40);
        } else if (i == kItemShaderCache) {
            std::snprintf(v, vs, "%s", sClearShaders ? "At next start" : "");
        } else if (i == kItemAimSensitivity) {
            std::snprintf(v, vs, "< %d%% >", sAimSensitivity);
        } else if (i == kItemCrosshairColor) {
            std::snprintf(v, vs, "< %s >", T(kCrosshairNames[sCrosshairColor]));
        } else if (i == kItemFastRun) {
            if (sFastRun == 0) {
                std::snprintf(v, vs, "< %s >", T("Off"));
            } else {
                std::snprintf(v, vs, "< %d%% >", kFastRunPercent[sFastRun]);
            }
        } else if (i == kItemHudEdge) {
            std::snprintf(v, vs, "< %s >", T(kHudEdgeNames[fhHudEdgeLevel()]));
        } else if (i == kItemFreeCamera) {
            std::snprintf(v, vs, "< %s >", T(kFreeCameraNames[sFreeCamera]));
        } else if (i == kItemCycleItems) {
            std::snprintf(v, vs, "%s", T("Required"));
        } else if (i == kItemMinimapOpacity) {
            std::snprintf(v, vs, "< %d%% >", sMinimapOpacity);
        } else if (i == kItemLeftStickSens || i == kItemRightStickSens) {
            std::snprintf(v, vs, "< %d%% >", i == kItemLeftStickSens ? sLeftStickSens : sRightStickSens);
        } else {
            std::snprintf(v, vs, "%s", T(values[i] ? "On" : "Off"));
        }
    }
    // An open page's name on the left of the top bar, between the L / R it steps with: "L  Controls  R".
    char tabs[64];
    std::snprintf(tabs, sizeof(tabs), tabCount > 1 ? "L  %s  R" : "%s", sTab != kTabHome ? T(kTabNames[sTab]) : "");
    const PanelHint hints[] = {{"B", kButtonRed, T("-Back")}, {"A", kButtonGreen, T("-Select")}};
    draw_panel(sShowDebug ? "SFA-NX OPTIONS" : tr("STAR FOX ADVENTURES OPTIONS"), sTab != kTabHome ? tabs : nullptr,
               rows, count, hints, 2, static_cast<float>(tallest) + kGapRows);
}

// The shader pack offer (see sOffer): three lines of text, then the choices or the updater's progress.
void draw_offer() {
    PanelRow rows[6];
    int n = 0;
    int percent = 0;
    char tag[32];
    const int state = sfaUpdaterState(&percent, tag, sizeof(tag));
    auto text = [&](const char* line) {
        rows[n].info = true;
        rows[n++].label = line;
    };
    auto choice = [&](const char* label, int index) {
        rows[n].label = label;
        rows[n].selected = sOfferRow == index;
        rows[n].gapBefore = index == 0;
        ++n;
    };
    if (sOffer == 1) {
        text(tr("No shader pack is installed. Without it the game pauses"));
        text(tr("briefly the first time it shows each new effect."));
        text(tr("Download it now (about 1 MB)?"));
        choice(tr("Download"), 0);
        choice(tr("Not now"), 1);
        choice(tr("Don't ask again"), 2);
    } else if (sOffer == 2) {
        static char line[64];
        if (state == 4) {
            std::snprintf(line, sizeof(line), tr("Downloading %d%%"), percent);
        } else {
            std::snprintf(line, sizeof(line), "%s", tr("Checking..."));
        }
        text(line);
    } else if (state == 5) {
        text(tr("Downloaded: used from the next start."));
        choice(tr("Restart now"), 0);  // B: later
    } else {
        static char line[96];
        if (state == 2) {
            std::snprintf(line, sizeof(line), "%s", tr("No shader pack found online."));
        } else {
            sfaUpdaterStatus(line, sizeof(line));  // the failure, e.g. "No network"
            const char* t = tr(line);
            if (t != line) {
                std::snprintf(line, sizeof(line), "%s", t);
            }
        }
        text(line);
        text(tr("(Later: - menu, Updates)"));
    }
    const PanelHint hints[] = {{"B", kButtonRed, tr("-Back")}, {"A", kButtonGreen, tr("-Select")}};
    draw_panel(tr("SHADER PACK"), nullptr, rows, n, hints, 2, 0.0f);
}

} // namespace

// Restart only (vi_shim.c): under hbloader the process lives on into the next NRO, so every service
// session we leave open stays open. A leaked apm session per run made the second relaunch in a row
// abort in libnx's applet init (2345-0031, its first step opens apm). Also puts the GPU clock back,
// so the next run doesn't save the boosted configuration as the original.
extern "C" void sfaSwitchMenuReleaseServices(void) {
    if (sApmReady) {
        if (sApmSaved) {
            apmSetPerformanceConfiguration(ApmPerformanceMode_Normal, sApmOriginal);
        }
        apmExit();  // drops our reference; libnx's appletExit drops its own
        sApmReady = false;
        sApmSaved = false;
    }
    if (sClkrstReady) {
        clkrstExit();
        sClkrstReady = false;
    }
}

// Called once per frame from VIWaitForRetrace (port/src/vi_shim.c), inside Aurora's ImGui frame. Loads the
// settings on the first call, then handles input, the shader tour and the overlays.
// L Stick Cycle: "D-Pad: <mode>" for 1.5 s after the L Stick press changed it, above the minimap, fading out over
// the last 0.3 s; text only with a drop shadow, like the FPS counter.
void draw_pad_toast() {
    const Uint64 age = SDL_GetTicks() - sPadToastMs;
    if (sPadToastMs == 0 || age >= 1500) {
        return;
    }
    char text[64];
    std::snprintf(text, sizeof(text), "%s: %s%s", tr("D-Pad"), tr(kPadModeNames[sPadMode]),
                  sPadMode == kPadSpells2 ? " 2" : "");
    const int alpha = age < 1200 ? 255 : static_cast<int>(255 * (1500 - age) / 300);
    ImDrawList* list = ImGui::GetForegroundDrawList();
    const float size = 30.0f;
    const ImVec2 pos(48.0f, ImGui::GetIO().DisplaySize.y * 0.6f);
    list->AddText(ImGui::GetFont(), size, ImVec2(pos.x + 2, pos.y + 2), IM_COL32(0, 0, 0, alpha * 200 / 255), text);
    list->AddText(ImGui::GetFont(), size, pos, IM_COL32(255, 255, 255, alpha), text);
}

extern "C" void sfaSwitchMenuFrame(void) {
    if (!sLoaded) {
        load_settings();
        load_settings_done();
    }
    sync_mapping();
    update_input();
    if (sTourAutoStart >= 0) {
        sTourAutoFrames = sfaShaderTourHasPlayer() ? sTourAutoFrames + 1 : 0;
        if (sTourAutoFrames >= 5 * 60 && sfaShaderTourStart(sTourAutoStart) != 0) {
            sTourAutoStart = -1;
        }
    }
    // Capture run: start once the player has stayed loaded for 5 s, quit through the game's own exit
    // (as Exit To Desktop) once the capture has finished.
    if (sCaptureHops >= 0) {
        if (!sCaptureStarted) {
            sCaptureFrames = sfaShaderTourHasPlayer() ? sCaptureFrames + 1 : 0;
            if (sCaptureFrames >= 5 * 60 && sfaShaderTourStartHere(sCaptureHops) != 0) {
                sCaptureStarted = true;
            }
        } else if (sfaShaderTourHereDone()) {
            sCaptureHops = -1;
            std::printf("[capture] quitting\n");
            fhRequestQuit();
        }
    }
    // Warm-up run: after 30 s (the seed merge and the cache load are done by then), count frames in which
    // neither the shader worker nor Aurora's pipeline queue has work and neither total moved; 20 s of that
    // means every recipe is built. Progress is logged every 30 s.
    if (sWarmup) {
        unsigned shaders = 0, pipes = 0;
        const bool busy = swdk_shader_activity(&shaders) > 0 || aurora_pipeline_activity(&pipes) > 0;
        const bool moved = shaders != sWarmupShaders || pipes != sWarmupPipes;
        sWarmupShaders = shaders;
        sWarmupPipes = pipes;
        sWarmupQuiet = busy || moved ? 0 : sWarmupQuiet + 1;
        if (++sWarmupFrames % (30 * 60) == 0) {
            std::printf("[warmup] %d s: %u shaders compiled, %u pipelines created%s\n", sWarmupFrames / 60,
                        shaders, pipes, busy ? ", busy" : "");
        }
        if (sWarmupFrames > 30 * 60 && sWarmupQuiet >= 20 * 60) {
            sWarmup = false;
            std::printf("[warmup] done after %d s: %u shaders compiled, %u pipelines created\n[capture] quitting\n",
                        sWarmupFrames / 60, shaders, pipes);
            fhRequestQuit();
        }
    }
    // The shader pack offer, once, a few seconds in (the title screen), never in test runs.
    if (!sOfferShown && sShaderOffer && !sOpen && sCaptureHops < 0 && sTourAutoStart < 0 && !sWarmup &&
        ++sOfferFrames > 8 * 60) {
        sOfferShown = true;
        if (sfaShaderDbVersion() == 0 && !sfaShaderDbPending()) {
            sOffer = 1;
            std::printf("[sfa-nx] shader pack offer shown (no pack installed)\n");
            sOfferRow = 0;
        }
    }
    sfaShaderTourFrame();
    update_fps();
    // Small profiler: one line beside the FPS counter; full profiler: the phase box under it.
    const bool profSmall = sfaProfEnabled() && sProfCompact;
    if (sShowFps || profSmall) {
        draw_fps(sShowFps, profSmall);
    }
    if (sfaProfEnabled() && !sProfCompact) {
        draw_profiler(sShowFps ? 52.0f : 12.0f);
    }
    if (sOpen) {
        draw_menu();
    } else if (sOffer != 0) {
        draw_offer();
    } else {
        draw_pad_toast();
    }
}

// Read by the game's camera and flight code (player.c, the Arwing and cloud-run objects, camera DLL 68)
// to flip the vertical look direction.
extern "C" int sfaSwitchInvertLook(void) { return sInvertLook ? 1 : 0; }
// Gameplay tweaks for the game code (Mods tab); see the kItemRumbleBlur.. comments for where each is used.
extern "C" int sfaTweakRumbleBlur(void) { return sRumbleBlur ? 1 : 0; }
extern "C" int sfaTweakFreeAim(void) { return sFreeAim ? 1 : 0; }
extern "C" int sfaTweakAimSlowdown(void) { return sAimSlowdown ? 1 : 0; }
extern "C" float sfaTweakAimSensitivity(void) { return static_cast<float>(sAimSensitivity) / 100.0f; }
extern "C" int sfaTweakFastClimb(void) { return sFastClimb ? 1 : 0; }
extern "C" int sfaTweakWallJump(void) { return sWallJump ? 1 : 0; }
extern "C" int sfaTweakAutoSave(void) { return sAutoSave ? 1 : 0; }
// Crosshair Colour as kCrosshairTintOn | 0xRRGGBB, 0 for the texture's own colours (dlls/engine/0/0.c
// GameUI_hudDraw). The flag bit lets black through as a real colour.
extern "C" unsigned sfaTweakCrosshairColor(void)
{
    return sCrosshairColor == 0 ? 0u : (kCrosshairTintOn | kCrosshairRgb[sCrosshairColor]);
}
extern "C" int sfaTweakFreezeCrosshair(void) { return sFreezeCrosshair ? 1 : 0; }
// Extra buttons (update_play_buttons). Fast run: Fox's top speed factor this frame (1 when L is not held).
extern "C" float sfaRunBoost(void) { return sRunBoost ? kFastRunPercent[sFastRun] / 100.0f : 1.0f; }
// Quick turn: 1 once per tap of L (player.c turns Fox round when it can, on foot).
extern "C" int sfaQuickTurnTake(void) {
    const int t = sTurnPending > 0;
    sTurnPending = 0;
    return t;
}
// Free camera: 1 while on, with the right stick (-1..1, down positive) in x / y. Camera DLL 66.
extern "C" int sfaFreeCamStick(float* x, float* y) {
    // Right Stick Sensitivity's curve applies to the free camera too (full tilt still turns at full speed)
    *x = sFreeCamX;
    *y = sFreeCamY;
    apply_stick_curve(*x, *y, sRightStickSens);
    return sFreeCamOn ? 1 : 0;
}
// Called by the normal follow camera (DLL 66) every update: the free camera is only offered while it runs.
extern "C" void sfaFreeCamTick(void) { sNormalCamFrame = sFrameNo; }
// D-Pad Spells panel open: the game hides the minimap (gameloop_main.c).
extern "C" int sfaSpellPadOpen(void) { return sSpellOpen ? 1 : 0; }
// Minimap Opacity in percent (0..100), read by Minimap_update (dlls/engine/49) every frame.
extern "C" int sfaMinimapOpacity(void) { return sMinimapOpacity; }
// Hide HUD, read by GameUI_hudDraw / hudDrawButtons (dlls/engine/0) and the minimap call (gameloop_main.c).
extern "C" int sfaHideHud(void) { return sHideHud ? 1 : 0; }
// What the game draws round the minimap's D-Pad icon while D-Pad Spells is open (dlls/engine/49
// sfaMinimapDrawSpellPad, in the game's own HUD font): each direction's (Up, Right, Down, Left) translated short
// name or NULL, the direction whose spell is on Y (-1 none), the directions to draw grey (bit d: Tricky commands
// he cannot do right now), and the page in view (1 or 2; 0 with one page or on Tricky's page).
extern "C" void sfaSpellPadLabels(const char* names[4], int* yellowDir, int* greyMask, int* page) {
    *yellowDir = -1;
    *greyMask = 0;
    *page = 0;
    if (sSpellTricky) {
        for (int d = 0; d < 4; ++d) {
            names[d] = (sTrickyOwned >> d & 1) ? tr(kTrickyShort[d]) : nullptr;
        }
        *greyMask = sTrickyOwned & ~sTrickyUsable;
        return;
    }
    for (int d = 0; d < 4; ++d) {
        const int at = spell_at(sSpellPage, d);
        names[d] = at >= 0 ? tr(kSpellShort[sSpellRows[at]]) : nullptr;
        if (at >= 0 && at == sSpellY) {
            *yellowDir = d;
        }
    }
    *page = sSpellTwoPages ? sSpellPage + 1 : 0;
}

// Accessors for other modules: ini values, frame step mode (game/src/main/pi_videoinit.c) and vsync pacing (vsync_switch.cpp).
extern "C" int sfaSwitchMenuIniValue(const char* key, int def) { return ini_value(key, def); }
extern "C" int sfaWholeFrameSteps(void) { return sWholeSteps ? 1 : 0; }
extern "C" int sfaVsyncPacing(void) { return sVsyncPace ? 1 : 0; }

// Called by the PADRead wrapper with PADRead's PADStatus[4]: adds port 1's GameCube buttons that are bound to
// ZL/ZR, keeps port 1 for the mapping page's tester, and clears all input while the menu is open (error kept).
extern "C" void sfaSwitchMenuFilterPad(void* status) {
    PADStatus* pads = static_cast<PADStatus*>(status);
    if (pads[0].err == PAD_ERR_NONE && sMapPad != nullptr) {
        for (int i = 0; i < PAD_BUTTON_COUNT; ++i) {
            if (sSources[i] >= kTrigger &&
                trigger_down(sMapPad, static_cast<SDL_GamepadAxis>(sSources[i] - kTrigger), 0.5f)) {
                pads[0].button |= kGc[i].bit;
            }
        }
    }
    // Test runs only (shader_tour= in switch_menu.ini): Ryujinx has no one to press buttons, so tap A
    // through the title and file select until the save's player exists.
    if ((sTourAutoStart >= 0 || (sCaptureHops >= 0 && !sCaptureStarted)) && !sfaShaderTourHasPlayer()) {
        static unsigned tap;
        if (++tap > 20 * 60 && tap % 90 < 6) {
            pads[0].err = PAD_ERR_NONE;
            pads[0].button |= PAD_BUTTON_A;
        }
    }
    sLastStatus = pads[0];  // raw values for the mapping page's tester, before the stick sensitivity
    if (!sOpen && sOffer == 0) {
        // Extra buttons (update_play_buttons): buttons a mode uses do not also reach the game
        if (pads[0].err == PAD_ERR_NONE) {
            // Left / Right Stick Sensitivity: the response curve on each stick (full tilt kept)
            apply_stick_curve_s8(pads[0].stickX, pads[0].stickY, sLeftStickSens);
            apply_stick_curve_s8(pads[0].substickX, pads[0].substickY, sRightStickSens);
            pads[0].button &= static_cast<u16>(~sStripBits);
            if (sStripStick) {
                pads[0].substickX = 0;
                pads[0].substickY = 0;
            }
            if (sItemPad && (sItemStickX != 0 || sItemStickY != 0)) {
                pads[0].substickX = sItemStickX;  // L Stick Cycle Items: the D-Pad as the C-Stick
                pads[0].substickY = sItemStickY;
            }
        }
        return;
    }
    for (int i = 0; i < PAD_CHANMAX; ++i) {
        const s8 err = pads[i].err;
        std::memset(&pads[i], 0, sizeof(PADStatus));
        pads[i].err = err;
    }
}
