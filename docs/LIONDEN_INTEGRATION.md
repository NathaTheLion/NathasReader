# Lion's Den: integration and Books roadmap

## Integration boundary

Manga and Anime are built into the same executable and use the same installed CIA title, chooser, and visual identity. On CIA, each engine is still isolated by an APT self-relaunch after normal cleanup. This is deliberate: both engines manage process-wide graphics, applet hooks, workers, and memory, and playback and navigation have been verified with this isolation. Avoid running both engines' services simultaneously merely to remove the brief restart. Keep the 3DSX exit-and-reopen behavior until a safe equivalent has been tested.

The v0.3.5 pass improves perceived continuity by removing the return splash, preserving the previous selection, and blocking held exit inputs. Its new panel tests cover clipping, malformed values, and previous-mode selection. Further integration work should prioritize shared presentation and consistent controls, then profile startup and shutdown on hardware before attempting any deeper lifecycle changes.

## Books recommendation

Reuse **[3dslibris](https://github.com/RigleGit/3dslibris)** rather than adding a third engine. Manga3DS was forked from it, and our tree already contains the inherited library browser, text renderer, FreeType fonts, bookmark and chapter menus, progress handling and format readers. The upstream project supports EPUB, TXT, FB2, MOBI, PDF and additional formats; our local copy may differ from the latest upstream release.

An alternative, [Drider](https://www.gamebrew.org/wiki/Drider_3DS), is an EPUB-focused Lua application using Lua Player Plus. It would add another runtime and duplicate capabilities we already compile. The original DS `dslibris` is also redundant because 3dslibris is its 3DS port.

### Practical implementation plan (not yet enabled)

1. Add a third **Books** destination and a versioned relaunch mode, available on both Old and New 3DS. Keep existing mode IDs and the installed title ID unchanged.
2. In `source/app/main_loop_controller.cpp`, dispatch the Browser state to the existing `App::browser_handleevent`, `browser_draw`, and warmup flow when Books is active. The current Browser branch always enters `MangaMenu()`. Restrict Manga-specific callbacks (`MangaTick15`, `MangaMenu`, prediction and CBZ passage handling) to Manga mode; restore the original reader's browser presentation and return-to-chooser behavior for Books.
3. Keep the existing SD install, bookmarks, fonts, and preferences compatible. Filter non-book content without moving or deleting existing downloads. Test local DRM-free EPUB, TXT, and PDF first, then verify FB2/MOBI and other formats separately.
4. Adapt browser chrome to the shared Lion's Den palette. Leave reading themes and font controls adjustable for legibility; don't force gold text on book pages.
5. Test opening, pagination, chapters, bookmarks, font changes, suspend/resume, repeated mode switching, and reopening saved progress on hardware. If online discovery is wanted later, add an opt-in public-domain catalog rather than a new reader engine.

Preserve the inherited 3dslibris/GPL and MuPDF/AGPL notices and corresponding source in distributed releases. See `LICENSE`, `AUTHORS.md`, and `THIRD_PARTY_NOTICES.md`.

## Hardware checks for the polish release

- Start and pause an episode, scrub to both ends of the seek bar, change volume, subtitle size/position, and top-screen width, then return to Anime browsing.
- Verify skip markers, progress, downloaded episode playback, and bottom-screen sleep/wake.
- Return with B or START from each main mode; hold the return button briefly and release it. Confirm the chooser remains open with the previous selection highlighted.
- Switch Manga → Anime → Manga several times. Confirm saved chapters, resume position, anime history and settings remain intact.
- Test an unavailable or interrupted stream and confirm exiting the error remains possible. Report any restart using the diagnostic log and Luma dump.
