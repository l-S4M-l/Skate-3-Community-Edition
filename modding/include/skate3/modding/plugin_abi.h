/* SPDX-License-Identifier: GPL-3.0-only */
/* ==== plugins ==== The ABI between the game and a plugin mod (HOST, Community Edition; docs/MODDING.md "Plugin mods",
 * research/modding/PLUGINS.md).
 *
 * A plugin mod is code that ships in its .sce instead of in the game (user, 2026-12-08: "pack as much code into the sce ... so were not
 * wasting compile time on fun code"): a .sce of type "plugin" holding mod/plugin.dll (x64), signed with the Community Edition release key
 * (mod/plugin.dll.sig; the launcher installs only signed plugins). The launcher copies each enabled plugin pack into gamedata\plugins\<id>;
 * the game loads every plugin it finds there and lists each one on Game Settings > Mods like a built-in mod, with the rows the plugin
 * declares. Without the pack the mod does not exist: no Mods entry, no code.
 *
 * Everything crosses this C interface (no C++ types: the plugin has its own C runtime and heap). Strings the game passes are valid for
 * the call; strings and tables the plugin returns stay valid while the plugin is loaded. Coordinates are the game's world: metres, +y up.
 * One export: `s3_plugin_api` (S3PluginGetApi). The game calls it with its ABI version; the plugin returns its table, or NULL when it
 * cannot work with that version. */
#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define S3PLUGIN_ABI_VERSION 1u
#define S3PLUGIN_ENTRY "s3_plugin_api"

/* A hit of the game's world collision. */
typedef struct S3PluginHit {
    float fraction;    /* 0..1 along the sweep */
    float position[3]; /* the contact point */
    float normal[3];   /* unit, pointing out of the surface toward the swept sphere */
} S3PluginHit;

/* What the game offers the plugin (valid while it is loaded). */
typedef struct S3PluginHost {
    uint32_t abi_version; /* S3PLUGIN_ABI_VERSION */
    uint32_t size;        /* sizeof(S3PluginHost) */
    void* context;
    /* A line for the game's log (written as "PLUGIN <id>: <line>"). */
    void (*log)(void* context, const char* line);
    /* A sphere of `radius` metres swept from `a` to `b` through the world's collision (TU3's fat-line query: the ground, buildings,
     * rails, props): 1 and *hit for the first contact along the way, 0 when the way is free. */
    int (*sweep)(void* context, const float a[3], const float b[3], float radius, S3PluginHit* hit);
    const char* pack_dir; /* the pack's folder (UTF-8): its mod\ holds the plugin's own files */
    const char* data_dir; /* the player's folder for this mod (local\mod-data\<id>, UTF-8; may not exist yet) */
    const char* test;     /* test aid: the env SKATE3_PLUGIN_TEST ("" when unset) */
} S3PluginHost;

/* ---- The HUD and the player's skater (since 2026-12-25). In a game that has them, the S3PluginHost given to create() is the front of an
 * S3PluginHostHud: host->size >= sizeof(S3PluginHostHud), then cast it. A table of its own rather than new members in the ones above, so
 * a plugin made before stays the same DLL, byte for byte, when it is built again (its signature holds). */

/* A corner of a shape on the HUD. Places are in the game's own HUD units: x 0..1280 is the middle 16:9 of the screen, y 0..720 from the
 * top. Colours 0..1, the last one the opacity. */
typedef struct S3PluginVertex {
    float x, y;
    float colour[4];
} S3PluginVertex;

/* A line of text in the HUD's font with a soft shadow, `x` its middle, `y` its top, `size` its line height. */
typedef struct S3PluginText {
    float x, y, size;
    float colour[4];
    const char* text;
} S3PluginText;

/* The player's own skater as the game's last tick left him (60 a second); all zero while there is none. */
typedef struct S3PluginSkater {
    uint32_t tick;           /* counts the scene's ticks */
    uint32_t physical_state; /* TU3's state number: 100 rolling, 103 taking off, 201 in the air, 500 and up off the board */
    const char* animation;   /* his animation graph's state, names with '.' between: "Motion.OnBoard.OnGround ... Anticipation ..." while
                                a pop is loaded, "... Manual.TailManual ..." in a manual, "Motion.OnBoard.Trick ..." ("" = none; valid
                                until the plugin's call returns) */
    float stick[2];          /* the left stick as the game reads it: x right, y up, -1..1, its dead zone taken out */
    float jump_stick[2];     /* the same the last time the game read it for a pop (PrepareJump): what pushes the board */
    uint32_t jump_reads;     /* counts those reads */
    uint32_t jumps;          /* counts the pops that left the ground */
    float velocity[3];       /* the board's, metres a second */
    float facing[3];         /* unit: the way he faces on the board (a pop pushes along it for a stick held forward) */
    float jump_velocity[3];  /* the velocity the last of those pops launched the board with (the game's own, set as `jumps` counts it) */
    float jump_push[3];      /* of that, what the left stick gave: the same pop less the one a stick at rest would have got */
} S3PluginSkater;

typedef struct S3PluginHostHud {
    S3PluginHost host;
    /* Fills the first `size` bytes of *out (sizeof(S3PluginSkater)). */
    void (*skater)(void* context, S3PluginSkater* out, uint32_t size);
    /* Draws on the HUD this frame, from within frame(): `vertex_count` corners, three to a triangle, then the lines of text over them (all
     * copied). Shown when the game's own On Screen Help is: not over a menu, a cutscene or a replay, nor with Game Settings > HUD off.
     * `hud_element`: the Movable HUD part it moves and sizes with, by its key ("manual_meter"), or NULL. One drawing a frame. */
    void (*draw)(void* context, const S3PluginVertex* vertices, uint32_t vertex_count, const S3PluginText* texts, uint32_t text_count,
                 const char* hud_element);
} S3PluginHostHud;

/* One row of the mod's page on Game Settings > Mods: a choice between named values (left / right step through them). The game keeps
 * the picked index in the mod's storage under `key` and tells the plugin (set_setting) before the first frame and on every change. */
typedef struct S3PluginSetting {
    const char* key;        /* saved under this key: letters, digits, '_' */
    const char* title;      /* the row's title */
    const char* values;     /* the choices, '\n' between them */
    uint32_t default_index; /* 0-based */
} S3PluginSetting;

/* The game's frame, as the plugin sees it (frame() is called once every presented frame while the plugin is loaded). */
typedef struct S3PluginFrame {
    uint32_t size;        /* sizeof(S3PluginFrame) */
    uint32_t scene;       /* counts map loads / travels: a new value = a new scene (start over) */
    uint32_t enabled;     /* the mod is switched on (Game Settings > Mods > <mod> > Enabled) */
    uint32_t allowed;     /* the plugin may take the player now: free roam (not a challenge, a cutscene, the Replay Editor, a demo,
                             an online challenge's round, the park editor; an online free skate is free roam: the other games
                             see the player as a T-posing skater at `focus`, facing the view's horizontal way, no board) */
    uint32_t held;        /* the game is held (paused, a menu, loading): nothing moves this frame */
    uint32_t hidden;      /* a hidden test run (no window input) */
    double seconds;       /* game time since the last frame (0 while held) */
    /* the pad (XInput's layout: wButtons bits, triggers 0..255, sticks -32768..32767); zero without a pad */
    uint32_t pad_connected;
    uint16_t buttons;
    uint8_t left_trigger, right_trigger;
    int16_t lx, ly, rx, ry;
    uint8_t keys[256];    /* virtual keys held now (1), the game window in front; the mouse buttons as VK_LBUTTON .. VK_XBUTTON2 */
    float mouse_dx, mouse_dy; /* window pixels the mouse moved since the last frame while the plugin held it (capture_mouse) */
    float wheel;          /* mouse wheel notches this frame (+ = rolled away) */
    float player[3];      /* the player's skater (the board while on it, else his feet), metres */
    float camera[3];      /* the game camera's position */
    float camera_forward[3]; /* and its unit view direction */
    float aspect;         /* the view's width / height */
} S3PluginFrame;

/* What the plugin wants this frame (zeroed by the game before each frame()). */
typedef struct S3PluginOutput {
    uint32_t possess;          /* 1: the plugin has the player: his skater held still and hidden, the view and world streaming below */
    float eye[3];              /* possess: the view's position */
    float forward[3];          /*          its unit direction */
    float fov_y_degrees;       /*          vertical field of view (0: the game's) */
    float focus[3];            /*          the world streams around this point */
    uint32_t place;            /* 1: put the player's skater here, on foot, now (also when giving him back: possess 0) */
    float place_at[3];         /*    his feet */
    float place_forward[3];    /*    the way he faces (horizontal) */
    uint32_t capture_mouse;    /* 1: hide the cursor and hold it in the window (mouse_dx / dy) */
    uint32_t crosshair;        /* 1: a small cross in the middle of the screen */
    char hud[64];              /* a line of text at the bottom of the screen ("" = none) */
} S3PluginOutput;

typedef struct S3PluginApi {
    uint32_t abi_version; /* S3PLUGIN_ABI_VERSION */
    uint32_t size;        /* sizeof(S3PluginApi) */
    const char* version;  /* the plugin's own version, for the log */
    uint32_t setting_count;
    const S3PluginSetting* settings;
    /* One instance for the game's run (it lives across scenes). NULL: the plugin cannot start (it said why through host->log). */
    void* (*create)(const S3PluginHost* host);
    void (*destroy)(void* plugin);
    void (*set_setting)(void* plugin, const char* key, uint32_t index);
    void (*frame)(void* plugin, const S3PluginFrame* in, S3PluginOutput* out);
} S3PluginApi;

typedef const S3PluginApi* (*S3PluginGetApi)(uint32_t host_abi_version);

#ifdef __cplusplus
}
#endif
