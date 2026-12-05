// Ant Colony - PSP homebrew (pspsdk, debug-screen text UI)
#include <pspkernel.h>
#include <pspdebug.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

PSP_MODULE_INFO("AntColony", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER);

#define pr pspDebugScreenPrintf
#define MENU_N 6
#define ATTACK_EVERY 45

typedef struct {
    float food, twigs;
    int workers, soldiers, eggs;
    int level, nursery, storage, barracks;
    int foodPct;
    int t, wave, nextAttack;
    int over, won;
    char msg[64];
} Colony;

static int running = 1;

static int exit_cb(int a, int b, void *c) { running = 0; sceKernelExitGame(); return 0; }
static int cb_thread(SceSize args, void *argp) {
    int id = sceKernelCreateCallback("exit_cb", exit_cb, NULL);
    sceKernelRegisterExitCallback(id);
    sceKernelSleepThreadCB();
    return 0;
}
static void setup_callbacks(void) {
    int t = sceKernelCreateThread("cb", cb_thread, 0x11, 0xFA0, 0, 0);
    if (t >= 0) sceKernelStartThread(t, 0, 0);
}

static int popCap(Colony *c)  { return 10 + c->level * 15; }
static float foodCap(Colony *c) { return 50.0f + c->level * 50 + c->storage * 40; }
static int ants(Colony *c) { return c->workers + c->soldiers; }

static void setmsg(Colony *c, const char *s) { strncpy(c->msg, s, 63); c->msg[63] = 0; }

static void init(Colony *c) {
    memset(c, 0, sizeof(*c));
    c->food = 40; c->twigs = 10;
    c->workers = 5; c->level = 1;
    c->foodPct = 70;
    c->nextAttack = ATTACK_EVERY;
    setmsg(c, "The queen awaits. Grow the colony!");
}

static void lose_ants(Colony *c, int n) {
    while (n-- > 0) {
        if (c->soldiers > 0) c->soldiers--;
        else if (c->workers > 0) c->workers--;
    }
}

static void tick(Colony *c) {
    if (c->over) return;
    c->t++;
    int a = ants(c);

    float gf = c->workers * (c->foodPct / 100.0f);
    float gt = c->workers - gf;
    c->food  += gf * 1.2f;
    c->twigs += gt * 0.6f;
    c->food  -= a * 0.35f + 1.0f;

    if (c->food > foodCap(c)) c->food = foodCap(c);
    if (c->twigs > 300) c->twigs = 300;

    // Queen lays eggs
    int every = 6 - c->nursery;
    if (every < 2) every = 2;
    if (c->t % every == 0 && c->food >= 6 && a + c->eggs < popCap(c)) {
        c->food -= 6; c->eggs++;
    }
    // Eggs hatch into workers
    if (c->t % 4 == 0 && c->eggs > 0) { c->eggs--; c->workers++; }

    // Starvation
    if (c->food <= 0) {
        c->food = 0;
        if (c->t % 2 == 0) { lose_ants(c, 1); setmsg(c, "Starvation! Ants are dying!"); }
    }

    // Spider attack
    if (--c->nextAttack <= 0) {
        c->nextAttack = ATTACK_EVERY;
        c->wave++;
        int strength = 3 + c->wave * 3;
        int defense = c->soldiers * 3 + c->barracks * 6 + c->level * 2;
        char buf[64];
        if (defense >= strength) {
            c->food += 15;
            snprintf(buf, sizeof(buf), "Wave %d: spider repelled! +15 food", c->wave);
        } else {
            int loss = (strength - defense + 2) / 3;
            lose_ants(c, loss);
            c->food -= 10; if (c->food < 0) c->food = 0;
            snprintf(buf, sizeof(buf), "Wave %d: spider raid! Lost %d ants", c->wave, loss);
        }
        setmsg(c, buf);
    }

    if (ants(c) == 0 && c->eggs == 0) { c->over = 1; setmsg(c, "The colony has perished..."); }
    if (c->level >= 5 && ants(c) >= 50) { c->over = 1; c->won = 1; setmsg(c, "VICTORY! The colony thrives!"); }
}

static void action(Colony *c, int sel, int dir) {
    char buf[64];
    switch (sel) {
    case 0: // soldier
        if (c->workers > 1 && c->food >= 15) { c->workers--; c->soldiers++; c->food -= 15; setmsg(c, "A worker became a soldier."); }
        else setmsg(c, "Need 15 food and 2+ workers.");
        break;
    case 1:
        if (c->nursery < 4 && c->twigs >= 30) { c->twigs -= 30; c->nursery++; setmsg(c, "Nursery built: faster eggs."); }
        else setmsg(c, "Need 30 twigs (max 4).");
        break;
    case 2:
        if (c->storage < 5 && c->twigs >= 25) { c->twigs -= 25; c->storage++; setmsg(c, "Storage built: more food space."); }
        else setmsg(c, "Need 25 twigs (max 5).");
        break;
    case 3:
        if (c->barracks < 5 && c->twigs >= 40) { c->twigs -= 40; c->barracks++; setmsg(c, "Barracks built: stronger defense."); }
        else setmsg(c, "Need 40 twigs (max 5).");
        break;
    case 4: {
        float tw = 50.0f * c->level, fd = 60.0f * c->level;
        if (c->level < 5 && c->twigs >= tw && c->food >= fd) {
            c->twigs -= tw; c->food -= fd; c->level++;
            snprintf(buf, sizeof(buf), "Anthill is now level %d!", c->level);
            setmsg(c, buf);
        } else if (c->level >= 5) setmsg(c, "Anthill is at max level.");
        else { snprintf(buf, sizeof(buf), "Need %d twigs and %d food.", (int)tw, (int)fd); setmsg(c, buf); }
        break; }
    case 5:
        c->foodPct += dir * 10;
        if (c->foodPct < 0) c->foodPct = 0;
        if (c->foodPct > 100) c->foodPct = 100;
        break;
    }
}

static const char *menuText(Colony *c, int i, char *b) {
    switch (i) {
    case 0: return "Train soldier        (15 food)";
    case 1: sprintf(b, "Build nursery  [%d/4]   (30 twigs)", c->nursery); return b;
    case 2: sprintf(b, "Build storage  [%d/5]   (25 twigs)", c->storage); return b;
    case 3: sprintf(b, "Build barracks [%d/5]   (40 twigs)", c->barracks); return b;
    case 4: sprintf(b, "Upgrade anthill [Lv%d]  (%d tw, %d food)", c->level, 50 * c->level, 60 * c->level); return b;
    default: sprintf(b, "< Foragers: %3d%% food / %3d%% twigs >", c->foodPct, 100 - c->foodPct); return b;
    }
}

static void draw(Colony *c, int sel) {
    char b[64];
    pspDebugScreenClear();
    pspDebugScreenSetXY(0, 0);
    pspDebugScreenSetTextColor(0xFF00FFFF);
    pr("=== ANT COLONY ===   Time: %ds  Wave: %d\n", c->t, c->wave);
    pspDebugScreenSetTextColor(0xFFFFFFFF);
    pr("\n");
    // Anthill drawing grows with level
    for (int i = 1; i <= c->level; i++) {
        pr("      ");
        for (int s = 0; s < 6 - i; s++) pr(" ");
        pr("/");
        for (int s = 0; s < i * 2 - 1; s++) pr(i == c->level && s == i - 1 ? "o" : "#");
        pr("\\\n");
    }
    pr("\n");
    pr("Food : %3d / %3d   Twigs: %3d\n", (int)c->food, (int)foodCap(c), (int)c->twigs);
    pr("Workers: %d  Soldiers: %d  Eggs: %d\n", c->workers, c->soldiers, c->eggs);
    pr("Population: %d / %d   Defense: %d\n", ants(c), popCap(c),
       c->soldiers * 3 + c->barracks * 6 + c->level * 2);
    pr("Next spider in %ds (strength %d)\n", c->nextAttack, 3 + (c->wave + 1) * 3);
    pr("\n");
    for (int i = 0; i < MENU_N; i++) {
        pspDebugScreenSetTextColor(i == sel ? 0xFF00FF00 : 0xFFAAAAAA);
        pr("%s %s\n", i == sel ? ">" : " ", menuText(c, i, b));
    }
    pspDebugScreenSetTextColor(0xFF00A5FF);
    pr("\n%s\n", c->msg);
    pspDebugScreenSetTextColor(0xFFFFFFFF);
    if (c->over) pr("\nGAME OVER - press START to restart\n");
    pspDebugScreenSetXY(0, 33);
    pr("UP/DOWN select  X do  LEFT/RIGHT ratio  START restart");
}

int main(void) {
    setup_callbacks();
    pspDebugScreenInit();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    Colony col;
    init(&col);
    int sel = 0, frames = 0, dirty = 1;
    unsigned int prev = 0;
    SceCtrlData pad;

    while (running) {
        sceDisplayWaitVblankStart();
        sceCtrlPeekBufferPositive(&pad, 1);
        unsigned int press = pad.Buttons & ~prev;
        prev = pad.Buttons;

        if (press & PSP_CTRL_UP)   { sel = (sel + MENU_N - 1) % MENU_N; dirty = 1; }
        if (press & PSP_CTRL_DOWN) { sel = (sel + 1) % MENU_N; dirty = 1; }
        if (!col.over) {
            if (press & PSP_CTRL_CROSS) { action(&col, sel, 0); dirty = 1; }
            if (press & PSP_CTRL_LEFT)  { action(&col, 5, -1); dirty = 1; }
            if (press & PSP_CTRL_RIGHT) { action(&col, 5, +1); dirty = 1; }
        }
        if ((press & PSP_CTRL_START) && col.over) { init(&col); frames = 0; dirty = 1; }

        if (++frames >= 60) { frames = 0; tick(&col); dirty = 1; }
        if (dirty) { draw(&col, sel); dirty = 0; }
    }
    sceKernelExitGame();
    return 0;
}
