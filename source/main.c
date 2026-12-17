/*
 * DS4 Color - experimental GoldHEN game plugin.
 *
 * The game already has an open controller handle. Rather than opening another
 * one, we borrow that handle after a successful input read and send an RGB
 * request. Nothing in the game's input buffer is changed.
 *
 * See README.md for the limitations and the first-console-test procedure.
 */
#include <Common.h>
#include <orbis/Pad.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "color.h"

#define PUBLIC __attribute__((visibility("default")))
#define HIDDEN __attribute__((weak, visibility("hidden")))

#define CONFIG_PATH "/data/GoldHEN/ds4_color.txt"
#define REFRESH_INTERVAL_US 250000ULL
#define HANDLE_SLOTS 8

PUBLIC const char *g_pluginName = "ds4_color";
PUBLIC const char *g_pluginDesc = "Custom DS4 light bar";
PUBLIC const char *g_pluginAuth = "DS4 Color contributors";
PUBLIC uint32_t g_pluginVersion = 0x00000001;

HOOK_INIT(scePadRead);
HOOK_INIT(scePadReadState);

typedef struct {
    int used;
    int32_t handle;
    uint64_t last_refresh;
} ControllerSlot;

static OrbisPadColor selected_color = {255, 0, 0, 255};
static ControllerSlot controllers[HANDLE_SLOTS];
static unsigned next_replacement;
static int plugin_ready;
static unsigned char refresh_busy;
static int read_hook_installed;
static int state_hook_installed;

/* Read once per game launch. Missing or malformed config keeps the red default.
 * The extra byte check prevents silently accepting a truncated file. */
static void load_color(void)
{
    selected_color = (OrbisPadColor){255, 0, 0, 255};

    FILE *file = fopen(CONFIG_PATH, "r");
    if (!file)
        return;

    char text[32];
    size_t length = fread(text, 1, sizeof(text) - 1, file);
    int extra = fgetc(file);
    int failed = ferror(file);
    fclose(file);
    text[length] = '\0';

    uint8_t rgb[3];
    if (!failed && extra == EOF && strlen(text) == length &&
        parse_color(text, rgb)) {
        selected_color.r = rgb[0];
        selected_color.g = rgb[1];
        selected_color.b = rgb[2];
    }
}

/* Called only while refresh_busy is held. An empty slot is preferred.
 * If all slots are occupied, recycle one instead of allocating memory
 * inside a controller input callback. */
static ControllerSlot *find_controller(int32_t handle)
{
    for (unsigned i = 0; i < HANDLE_SLOTS; ++i) {
        if (controllers[i].used && controllers[i].handle == handle)
            return &controllers[i];
    }

    unsigned i = 0;
    while (i < HANDLE_SLOTS && controllers[i].used)
        ++i;

    if (i == HANDLE_SLOTS)
        i = next_replacement++ % HANDLE_SLOTS;

    controllers[i] = (ControllerSlot){0, handle, 0};
    return &controllers[i];
}

/* Input reads can happen hundreds of times a second. Limit LED traffic to
 * four requests per second per handle. If two threads read at once, skip
 * the redundant refresh rather than block the game's input thread.
 *
 * This is a best-effort refresh, not an exclusive lock on the light bar.
 * A game can still send its own color in between our requests. */
static void refresh_light_bar(int32_t handle)
{
    if (handle < 0 || !__atomic_load_n(&plugin_ready, __ATOMIC_ACQUIRE))
        return;

    if (__atomic_test_and_set(&refresh_busy, __ATOMIC_ACQUIRE))
        return;

    if (__atomic_load_n(&plugin_ready, __ATOMIC_ACQUIRE)) {
        ControllerSlot *slot = find_controller(handle);
        uint64_t now = sceKernelGetProcessTime();

        if (!slot->used || now < slot->last_refresh ||
            now - slot->last_refresh >= REFRESH_INTERVAL_US) {
            slot->used = 1;
            slot->last_refresh = now;

            /* Pass a local copy because the SDK API takes a writable pointer.
             * Ignore failures: lighting must never change the input result. */
            OrbisPadColor color = selected_color;
            (void)scePadSetLightBar(handle, &color);
        }
    }

    __atomic_clear(&refresh_busy, __ATOMIC_RELEASE);
}

/* Call the original function first. Return its result unchanged even when
 * lighting fails. scePadRead returns a sample count, whereas ReadState
 * returns zero on success. */
int32_t scePadRead_hook(int32_t handle, OrbisPadData *data, int32_t count)
{
    int32_t result = HOOK_CONTINUE(
        scePadRead, int32_t (*)(int32_t, OrbisPadData *, int32_t),
        handle, data, count);

    if (result > 0 && data && count > 0)
        refresh_light_bar(handle);

    return result;
}

int32_t scePadReadState_hook(int32_t handle, OrbisPadData *data)
{
    int32_t result = HOOK_CONTINUE(
        scePadReadState, int32_t (*)(int32_t, OrbisPadData *),
        handle, data);

    if (result == 0 && data)
        refresh_light_bar(handle);

    return result;
}

/* GoldHEN calls this when the game plugin is loaded. Load the pad library
 * before installing any detours, and start refreshing only after setup.
 * The SDK's trampoline implementation is firmware-sensitive; test on a
 * single game before enabling this for every title. */
PUBLIC int32_t plugin_load(int32_t argc, const char *argv[])
{
    (void)argc;
    (void)argv;

    const char *sandbox = sceKernelGetFsSandboxRandomWord();
    if (!sandbox)
        return -1;

    char module_path[256];
    int length = snprintf(module_path, sizeof(module_path),
                          "/%s/common/lib/libScePad.sprx", sandbox);
    if (length < 0 || (size_t)length >= sizeof(module_path))
        return -1;

    int module_handle = 0;
    if (sys_dynlib_load_prx(module_path, &module_handle) < 0)
        return -1;

    load_color();
    memset(controllers, 0, sizeof(controllers));
    next_replacement = 0;

    /* Use the same 32-bit detour mode as GamePad Helper, but call the
     * original read stubs rather than modify any extended read functions.
     * Check the returned stub before treating a hook as installed. */
    Detour_Construct(&Detour_scePadRead, DetourMode_x32);
    read_hook_installed = Detour_DetourFunction(
        &Detour_scePadRead, (uint64_t)scePadRead,
        (void *)scePadRead_hook) != NULL;

    Detour_Construct(&Detour_scePadReadState, DetourMode_x32);
    state_hook_installed = Detour_DetourFunction(
        &Detour_scePadReadState, (uint64_t)scePadReadState,
        (void *)scePadReadState_hook) != NULL;

    if (!read_hook_installed && !state_hook_installed)
        return -1;

    __atomic_store_n(&plugin_ready, 1, __ATOMIC_RELEASE);
    return 0;
}

/* Stop sending color requests before removing the hooks. The SDK handles
 * restoring the original code. Live unloading while a game is polling
 * input has not been validated; close the game before removing the plugin. */
PUBLIC int32_t plugin_unload(int32_t argc, const char *argv[])
{
    (void)argc;
    (void)argv;
    __atomic_store_n(&plugin_ready, 0, __ATOMIC_RELEASE);

    if (state_hook_installed)
        UNHOOK(scePadReadState);
    if (read_hook_installed)
        UNHOOK(scePadRead);

    state_hook_installed = 0;
    read_hook_installed = 0;
    return 0;
}

/* PRX entry points required by the SDK's runtime. GoldHEN calls the plugin
 * entry points above separately. */
HIDDEN int32_t module_start(int64_t argc, const void *args)
{
    (void)argc;
    (void)args;
    return 0;
}

HIDDEN int32_t module_stop(int64_t argc, const void *args)
{
    (void)argc;
    (void)args;
    return 0;
}
