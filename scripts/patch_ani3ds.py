"""Apply LionDen's integration to the fresh, pinned Ani3DS sources.

Each edit must match exactly once. A changed upstream revision fails the build
instead of silently losing navigation or diagnostic hooks.
Run from the extracted Ani3DS source tree.
"""

from pathlib import Path


def patch(file, before, after):
    p = Path(file)
    text = p.read_text(encoding="utf-8")
    if text.count(before) != 1:
        raise SystemExit(f"Unexpected Ani3DS source in {file}: {before[:80]}")
    p.write_text(text.replace(before, after), encoding="utf-8")


main = "src/main3ds.c"
gui = "src/gui.c"
player = "vp/vp.c"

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
        modal(M_EXIT, 0, envIsHomebrew() ? "Exit to Homebrew Launcher?" : "Return to LionDen?");
        return;
    }
    if (k & KEY_B) {
        if (g_tab != TAB_HOME) { g_tab = TAB_HOME; return; }
        modal(M_EXIT, 0, envIsHomebrew() ? "Exit to Homebrew Launcher?" : "Return to LionDen?");
        return;
    }''')
patch(gui, '        gx_text_fit(x, 3, S_SMALL, RGB(C_GOLD), notice, wx - x - 8);\n    }', '''        gx_text_fit(x, 3, S_SMALL, RGB(C_GOLD), notice, wx - x - 8);
    } else if (section && *section) {
        float x = 14 + gx_text_w("ani3ds", S_SMALL) + gx_text_w(section, S_SMALL) + 10;
        gx_text_fit(x, 3, S_SMALL, RGB(C_GOLD), envIsHomebrew() ? "START: exit" : "START: LionDen menu", wx - x - 8);
    }''')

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
