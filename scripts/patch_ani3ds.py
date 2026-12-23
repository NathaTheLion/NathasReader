"""Apply LionDen's integration to the fresh, pinned Ani3DS sources.

Each edit must match its expected count. A changed upstream revision fails the build
instead of silently losing navigation or diagnostic hooks.
Run from the extracted Ani3DS source tree.
"""

from pathlib import Path


def patch(file, before, after, count=1):
    p = Path(file)
    text = p.read_text(encoding="utf-8")
    if text.count(before) != count:
        raise SystemExit(f"Unexpected Ani3DS source in {file}: {before[:80]}")
    p.write_text(text.replace(before, after), encoding="utf-8")


main = "src/main3ds.c"
gui = "src/gui.c"
player = "vp/vp.c"
panel = "src/panel.c"

patch(main, "u32 __stacksize__ = 2 * 1024 * 1024;", "extern void lionden_back(void);\nextern void lionden_trace(const char *stage);")
patch(main, "int main(int argc, char **argv)", "int lionden_anime_main(int argc, char **argv)")
patch(main, "    gfxInitDefault();", '    lionden_trace("anime native graphics init");\n    gfxInitDefault();')
patch(main, "if (k & KEY_START) return 0;", "if (raw & (KEY_START | KEY_B)) { lionden_back(); return 0; }")
patch(main, 'START exit\\nSELECT graphical interface\\nSettings: tap below\\n"\n                            : "X search\\nSTART exit', 'B / START return / exit\\nSELECT graphical interface\\nSettings: tap below\\n"\n                            : "X search\\nB / START return / exit')
patch(main, "    int checked = tls_check_run();", '    lionden_trace("anime network initialized");\n    int checked = tls_check_run();')
patch(main, '    app_log("exit: interface left");', '    lionden_trace("anime interface left; stopping workers");\n    app_log("exit: interface left");')
patch(main, '    app_log("exit: graphics released");', '    lionden_trace("anime services and graphics released");\n    app_log("exit: graphics released");')

patch(gui, "static int g_dirty = 1, g_anim, g_quit_gui, g_switch;", "extern void lionden_back(void);\nstatic int g_dirty = 1, g_anim, g_quit_gui, g_switch;")
patch(gui, "    if (m == M_EXIT) g_quit_gui = 1;", "    if (m == M_EXIT) { lionden_back(); g_quit_gui = 1; }")
patch(gui, '    if (k & KEY_START) { modal(M_EXIT, 0, "Leave ani3ds?"); return; }\n    if ((k & KEY_B) && g_tab != TAB_HOME) { g_tab = TAB_HOME; return; }', '''    if (k & KEY_START) {
        modal(M_EXIT, 0, envIsHomebrew() ? "Exit to Homebrew Launcher?" : "Return to Lion's Den?");
        return;
    }
    if (k & KEY_B) {
        if (g_tab != TAB_HOME) { g_tab = TAB_HOME; return; }
        modal(M_EXIT, 0, envIsHomebrew() ? "Exit to Homebrew Launcher?" : "Return to Lion's Den?");
        return;
    }''')
patch(gui, '        gx_text_fit(x, 3, S_SMALL, RGB(C_GOLD), notice, wx - x - 8);\n    }', '''        gx_text_fit(x, 3, S_SMALL, RGB(C_GOLD), notice, wx - x - 8);
    } else if (section && *section) {
        float x = 14 + gx_text_w("ani3ds", S_SMALL) + gx_text_w(section, S_SMALL) + 10;
        gx_text_fit(x, 3, S_SMALL, RGB(C_GOLD), envIsHomebrew() ? "START: exit" : "START: Lion's Den", wx - x - 8);
    }''')

# Brand only the presentation layer. Keep upstream paths, engine version,
# scraper, input targets and playback lifecycle unchanged.
Path("src/lionden_brand.h").write_bytes(
    (Path(__file__).resolve().parents[1] / "include/lionden_brand.h").read_bytes()
)
Path("src/lionden_panel_math.h").write_bytes(
    (Path(__file__).resolve().parents[1] / "include/lionden_panel_math.h").read_bytes()
)
patch(gui, '#include "vp.h"', '#include "vp.h"\n#include "lionden_brand.h"')
patch(gui, '''/* ------------------------------------------------------------ look (miruro's dark theme, "iris" accent) */
#define C_BG     0x0b0b10
#define C_PANEL  0x17171f
#define C_PANEL2 0x24242f
#define C_LINE   0x2e2e3c
#define C_TEXT   0xf2f2f7
#define C_SUB    0xadadbd
#define C_DIM    0x70707f
#define C_ACC    0x8b7cf8
#define C_ACCD   0x4a3fa6
#define C_GOLD   0xffc552
#define C_ORANGE 0xf59e5b
#define C_RED    0xf0627a''', '''/* Lion's Den: the same shared black and gold palette as Manga. */
#define C_BG     LIONDEN_BG
#define C_PANEL  LIONDEN_PANEL
#define C_PANEL2 0x29251c
#define C_LINE   0x463d2a
#define C_TEXT   LIONDEN_TEXT
#define C_SUB    LIONDEN_MUTED
#define C_DIM    0x9b9586
#define C_ACC    LIONDEN_GOLD
#define C_ACCD   0x594619
#define C_GOLD   LIONDEN_GOLD
#define C_ON_ACC LIONDEN_BG
#define C_ORANGE 0xf5ae63
#define C_RED    0xf07c73''')
patch(gui, '"ani3ds"', '"Lion\'s Den"', count=5)
patch(gui, '"ani3ds " VERSION', '"Lion\'s Den / Anime"')
patch(gui, r'"ani-cli for the New 3DS \xc2\xb7 source: miruro.cx \xc2\xb7 GPL-3.0"', '"Ani3DS " VERSION " engine / miruro.cx / GPL-3.0"')
patch(gui, '"Update available v%s"', '"Engine update v%s"')
patch(gui, '0x15142a', '0x302711', count=2)
patch(gui, '0x1d1b2e', '0x30281b')
patch(gui, '0x2a2550', '0x392e16')
patch(gui, 'RGB(0xe0e0e8)', 'RGB(C_TEXT)', count=5)
patch(gui, 'RGB(0xc8c8d2)', 'RGB(C_SUB)', count=4)
patch(gui, 'gx_vgrad(0, 0, TOP_W, 22, RGBA(C_BG, 170), RGBA(C_BG, 0));', '''gx_rect(0, 0, TOP_W, 22, RGBA(C_BG, 225));
    gx_rect(0, 21, TOP_W, 1, RGB(C_LINE));''')
patch(gui, 'static void top_empty(const char *section, const char *l1, const char *l2)', '''/* Shared one-bit emblem, drawn in runs to keep the empty screens cheap. */
static void lion_mark(float x, float y, float size)
{
    float unit = size / LIONDEN_MARK_SIZE;
    for (unsigned j = 0; j < LIONDEN_MARK_SIZE; ++j) {
        unsigned row = lionden_mark_rows[j];
        for (unsigned i = 0; i < LIONDEN_MARK_SIZE;) {
            if (!(row & (1u << i))) { ++i; continue; }
            unsigned end = i + 1;
            while (end < LIONDEN_MARK_SIZE && (row & (1u << end))) ++end;
            gx_rect(x + i * unit, y + j * unit, (end - i) * unit, unit, RGB(C_ACC));
            i = end;
        }
    }
}

static void top_empty(const char *section, const char *l1, const char *l2)''')
patch(gui, '    gx_text_c(TOP_W / 2, 92, 0.9f, RGB(C_ACC), "Lion\'s Den");', '''    lion_mark(TOP_W / 2 - 24, 38, 48);
    gx_text_c(TOP_W / 2, 92, 0.9f, RGB(C_ACC), "Lion's Den");''')
patch(gui, 'RGB(on ? C_TEXT : C_DIM), names[i]', 'RGB(on ? C_ACC : C_SUB), names[i]')
patch(gui, '        int on = i == g_tab;\n        gx_text_c', '''        int on = i == g_tab;
        if (on) gx_rrect(x + 3, 3, w - 6, TAB_H - 6, 6, RGB(C_PANEL2));
        gx_text_c''')
patch(gui, 'RGB(focus ? C_TEXT : C_SUB), k_shelf', 'RGB(focus ? C_ACC : C_SUB), k_shelf')
patch(gui, '"Y  Retry", RGB(C_ACC), RGB(C_TEXT)', '"Y  Retry", RGB(C_ACC), RGB(C_ON_ACC)', count=2)
patch(gui, 'RGB(first ? C_TEXT : C_SUB), a', 'RGB(first ? C_ON_ACC : C_SUB), a')
patch(gui, 'RGB(first ? C_SUB : C_TEXT), b', 'RGB(first ? C_SUB : C_ON_ACC), b')
patch(gui, 'if (i == g_last_idx && !sel) gx_frame_rr', 'if (sel || i == g_last_idx) gx_frame_rr')
patch(gui, 'sel ? RGB(C_TEXT) : e->filler', 'sel ? RGB(g_subscan && availability < 0 ? C_TEXT : C_ON_ACC) : e->filler')
patch(gui, 'RGB(dub ? C_ORANGE : C_ACC)', 'RGB(C_ACC)')
patch(gui, 'RGB(C_TEXT), "SUB");', 'RGB(dub ? C_SUB : C_ON_ACC), "SUB");')
patch(gui, 'RGB(g_show.dub || dub ? C_TEXT : C_DIM), "DUB"', 'RGB(dub ? C_ON_ACC : g_show.dub ? C_SUB : C_DIM), "DUB"')
patch(gui, 'gx_tri(22, 42, 22, 56, 33, 49, RGB(C_TEXT));', 'gx_tri(22, 42, 22, 56, 33, 49, RGB(C_ON_ACC));')
patch(gui, 'gx_text_fit(38, 41, S_BODY, RGB(C_TEXT), t, pw - 36);', 'gx_text_fit(38, 41, S_BODY, RGB(C_ON_ACC), t, pw - 36);')
patch(gui, 'gx_text_c(BOT_W/2,95,S_BODY,RGB(C_TEXT),"Selected episode");', 'gx_text_c(BOT_W/2,95,S_BODY,RGB(C_ON_ACC),"Selected episode");')
patch(gui, 'gx_text_c(95, 141, S_BODY, RGB(C_TEXT), g_modal==M_DL_BULK?', 'gx_text_c(95, 141, S_BODY, RGB(C_ON_ACC), g_modal==M_DL_BULK?')

# The classic interface also provides the lower-screen playback controls.
# Console ANSI yellow is the nearest available colour to the GUI gold.
patch(main, r'\x1b[36;1m', r'\x1b[33;1m', count=4)
patch(main, r'\x1b[36m', r'\x1b[33m', count=3)
patch(main, r'\x1b[30;47m', r'\x1b[30;43m', count=6)
patch(main, r'\x1b[33;1mani3ds " VERSION "', r"\x1b[33;1mLion's Den", count=2)
patch(main, r'\x1b[0m  - ani-cli for the New 3DS', r'\x1b[0m  - New 3DS')
patch(main, '"ani3ds - continue watching"', '"Lion\'s Den - continue watching"')
patch(main, '"ani3ds starting...', '"Lion\'s Den Anime starting...')

# The graphical playback panel has its own RGB565 software renderer; it
# does not inherit GUI or ANSI colours. Keep its input layout unchanged.
patch(panel, '#include "overlay.h"', '#include "overlay.h"\n#include "lionden_brand.h"\n#include "lionden_panel_math.h"')
patch(panel, '''#define BG COLOR(0x10111f)
#define CARD COLOR(0x21233b)
#define EDGE COLOR(0x393c59)
#define WHITE COLOR(0xf6f6ff)
#define DIM COLOR(0xb4b7d1)
#define LILAC COLOR(0xb8a5ff)
#define MINT COLOR(0x69e4c4)
#define ACCENT COLOR(0x8460ed)''', '''#define BG COLOR(LIONDEN_BG)
#define CARD COLOR(0x29251c)
#define EDGE COLOR(0x463d2a)
#define WHITE COLOR(LIONDEN_TEXT)
#define DIM COLOR(LIONDEN_MUTED)
#define GOLD COLOR(LIONDEN_GOLD)
#define MINT COLOR(0x69e4c4) /* charging indicator */
#define ACCENT GOLD
#define ON_ACCENT BG''')
patch(panel, 'LILAC', 'GOLD', count=8)
patch(panel, 'COLOR(0x372e60)', 'COLOR(0x392e16)')
patch(panel, 'COLOR(0x666989)', 'COLOR(0x77633a)')
patch(panel, 'COLOR(0xffbf55) : COLOR(0x49d5ff)', 'COLOR(0xffcf78) : COLOR(0xc8bc9e)')
patch(panel, 'g_autoskip ? WHITE : DIM', 'g_autoskip ? ON_ACCENT : DIM')
patch(panel, 'g_subs_on ? WHITE : DIM', 'g_subs_on ? ON_ACCENT : DIM')
patch(panel, 'static void triangle(int x, int y, int r)', 'static void triangle(int x, int y, int r, u16 color)')
patch(panel, 'rect(x-r+i, y-h, 1, 2*h, WHITE);', 'rect(x-r+i, y-h, 1, 2*h, color);')
patch(panel, 'triangle(162, 118, 10);', 'triangle(160, 118, 10, ON_ACCENT);')
patch(panel, 'triangle(282, 118, 8);', 'triangle(282, 118, 8, WHITE);')
patch(panel, 'rect(152, 108, 6, 20, WHITE); rect(162, 108, 6, 20, WHITE);', 'rect(152, 108, 6, 20, ON_ACCENT); rect(162, 108, 6, 20, ON_ACCENT);')
patch(panel, 'preview >= 0 ? GOLD : MINT, preview', 'preview >= 0 ? GOLD : s->buffering ? GOLD : s->paused ? DIM : WHITE, preview')

# Rendering-only hardening: the panel originally trusted every rectangle
# and directly converted media timestamps to pixel offsets. Clip writes and
# sanitize the displayed values without changing seek or decoder behaviour.
patch(panel, 'static void rect(int x, int y, int w, int h, u16 color)\n{', 'static void rect(int x, int y, int w, int h, u16 color)\n{\n    if (!lionden_clip_panel_rect(&x, &y, &w, &h)) return;')
patch(panel, '''    int pos = s->dur > 0 ? (int)(288 * at / s->dur) : 0;
    int buf = s->dur > 0 ? (int)(288 * (s->pos+s->buffered) / s->dur) : 0;
    pos = pos < 0 ? 0 : pos > 288 ? 288 : pos;
    buf = buf < 0 ? 0 : buf > 288 ? 288 : buf;''', '''    int pos = lionden_timeline_px(at, s->dur, 288);
    int buf = lionden_timeline_px(s->pos + s->buffered, s->dur, 288);''')
patch(panel, 'if (!skip_visible(panel.track, i, s->dur)) continue;', 'if (!panel.track || !skip_visible(panel.track, i, s->dur)) continue;')
patch(panel, 'int start = (int)(288 * r->start / s->dur);', 'int start = lionden_timeline_px(r->start, s->dur, 288);')
patch(panel, 'int end = r->end >= s->dur ? 288 : (int)(288 * r->end / s->dur);', 'int end = lionden_timeline_px(r->end, s->dur, 288);\n        if (start >= 288 || end < start) continue;')
patch(panel, 'clock_text(b, (int)at);', 'clock_text(b, lionden_display_seconds(at));')
patch(panel, 'clock_text(b, (int)s->dur);', 'clock_text(b, lionden_display_seconds(s->dur));')
patch(panel, '(int)s->buffered);', 'lionden_display_seconds(s->buffered));')
patch(panel, 'panel.duration = s->dur;', 'panel.duration = s->dur > 1 && s->dur <= INT_MAX ? s->dur : 0;')
patch(panel, 'if (s->dur <= 0) strcpy(b,"--:--");', 'if (!(s->dur > 0) || s->dur > INT_MAX) strcpy(b,"--:--");')
patch(panel, 'panel.episode, !strcmp', 'panel.episode ? panel.episode : "--", !strcmp')

# Persistent crash breadcrumbs are deliberately limited to main-thread
# transitions; don't log stream URLs, credentials or per-frame activity.
patch(player, "int vp_play(const char *url, const char *referer, const char *title, char *err, size_t errlen)\n{", '''extern void lionden_trace(const char *stage);
int vp_play(const char *url, const char *referer, const char *title, char *err, size_t errlen)
{
    lionden_trace("anime playback entering");''')
patch(player, "    int r = avformat_open_input(&c->fmt, open_url ? open_url : url, ifmt, &opts);", '    lionden_trace("anime opening media input");\n    int r = avformat_open_input(&c->fmt, open_url ? open_url : url, ifmt, &opts);')
patch(player, "    r = avformat_find_stream_info(c->fmt, NULL);", '    lionden_trace("anime probing streams");\n    r = avformat_find_stream_info(c->fmt, NULL);')
patch(player, "    vp_net_startup_end();\n    c->vidx = av_find_best_stream", '    lionden_trace("anime stream probing complete");\n    vp_net_startup_end();\n    c->vidx = av_find_best_stream')
patch(player, '        if (video_setup(c)) { snprintf(err, errlen, "hardware video decoder unavailable"); goto out; }', '''        char stage[120];
        /* MVD reads input buffers with the modern LINEAR mapping. Reject
           legacy launch environments instead of risking a sysmodule crash. */
        void *probe = linearAlloc(4096);
        if (!probe) { lionden_trace("anime linear allocation failed"); snprintf(err, errlen, "insufficient linear memory for video decoder"); goto out; }
        uintptr_t linear_addr = (uintptr_t)probe;
        linearFree(probe);
        snprintf(stage, sizeof stage, "anime linear mapping %08lx", (unsigned long)linear_addr);
        lionden_trace(stage);
        if (linear_addr < 0x30000000u || linear_addr >= 0x40000000u) {
            lionden_trace("anime legacy linear mapping rejected");
            snprintf(err, errlen, "video needs modern linear memory; launch updated LionDen CIA");
            goto out;
        }
        snprintf(stage, sizeof stage, "anime MVD setup %dx%d (linear free %lu KB)", c->vpar->width, c->vpar->height, (unsigned long)(linearSpaceFree() >> 10));
        lionden_trace(stage);
        if (video_setup(c)) { lionden_trace("anime MVD setup failed"); snprintf(err, errlen, "hardware video decoder unavailable"); goto out; }
        lionden_trace("anime MVD setup complete");''')
patch(player, "        Result nr = ndspInit();", '        lionden_trace("anime audio setup");\n        Result nr = ndspInit();')
patch(player, "    treader = threadCreate(reader_thread, c, 96 * 1024, prio + 1, -2, false);", '    lionden_trace("anime starting playback workers");\n    treader = threadCreate(reader_thread, c, 96 * 1024, prio + 1, -2, false);')
patch(player, "        if (!started && vready && aready && !paused) {\n            started = 1;", '        if (!started && vready && aready && !paused) {\n            lionden_trace("anime prebuffer ready");\n            started = 1;')
patch(player, '    if (err[0]) { vp_log("error: %s", err); ret = -1; }', '    if (err[0]) { vp_log("error: %s", err); ret = -1; }\n    lionden_trace(ret < 0 ? "anime playback returned error" : "anime playback returned normally");')
