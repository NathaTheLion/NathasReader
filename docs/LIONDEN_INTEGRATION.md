# Lion's Den: integration and Books roadmap

## Integration boundary

Manga and Anime are built into the same executable and use the same installed CIA title, chooser, and visual identity. On CIA, each engine is still isolated by an APT self-relaunch after normal cleanup. This is deliberate: both engines manage process-wide graphics, applet hooks, workers, and memory, and playback and navigation have been verified with this isolation. Avoid running both engines' services simultaneously merely to remove the brief restart. Keep the 3DSX exit-and-reopen behavior until a safe equivalent has been tested.

The v0.3.5 pass improves perceived continuity by removing the return splash, preserving the previous selection, and blocking held exit inputs. Its new panel tests cover clipping, malformed values, and previous-mode selection. Further integration work should prioritize shared presentation and consistent controls, then profile startup and shutdown on hardware before attempting any deeper lifecycle changes.

## Books recommendation

Reuse **[3dslibris](https://github.com/RigleGit/3dslibris)** rather than adding a third engine. Manga3DS was forked from it, and our tree already contains the inherited library browser, text renderer, FreeType fonts, bookmark and chapter menus, progress handling and format readers. The upstream project supports EPUB, TXT, FB2, MOBI, PDF and additional formats; our local copy may differ from the latest upstream release.

An alternative, [Drider](https://www.gamebrew.org/wiki/Drider_3DS), is an EPUB-focused Lua application using Lua Player Plus. It would add another runtime and duplicate capabilities we already compile. The original DS `dslibris` is also redundant because 3dslibris is its 3DS port.

### v0.4.0 implementation

- Add Books as mode 2, preserving Manga/Anime mode IDs and the installed title ID. Both reader modes use the native 3DSLibris engine, with separate browsing and Manga-specific prefetch/history callbacks disabled in Books mode.
- Reuse the black-and-gold menu canvas for the online and offline Books browser. Use the official Gutenberg XML OPDS catalog for search and acquisition links. Parse bounded feeds via the existing Expat build; no DTDs or untrusted acquisition hosts. The user selects each download; validate EPUB structure before publishing the SD file.
- Store Gutenberg files as gutenberg-ID.epub with optional bookpgID title/author metadata. The current reader owns book progress and bookmarks. Local root-folder imports remain available even if the network is down. No data migration or removal of manga chapters is required.
- Test EPUB opening and page changes, bookmarks, font changes, suspend/resume, offline reopening, and repeated switching on a real console. Verify provider search, pagination, a cancelled download, a completed download, and a second open with Wi-Fi off. Test Y width-fit on a manhwa strip; existing decoder ceilings remain in force.

### v0.4.1 novel discovery

The mode 2 label is now Novels. NovelFull is the primary catalog using its popularity list, title search and paginated chapter list. The provider adapter parses the selected chapter's text container only, converts HTML into plain UTF-8, and saves an ID-derived TXT file atomically for native reading and offline reuse. A small novelfull-last metadata record retains the most recently selected series and chapter; returning to the mode restores the chapter list. No automatic full-series downloads or third-party content are bundled. Actual source availability depends on the remote site and the console's network.

The classic Gutenberg catalog remains optional; acquisition feeds can identify books by versioned URN, so alternate format entries are now merged by Gutenberg numeric ID.

### Planned next releases

**v0.4.x - novel discovery reliability**: verify online popularity/search, individual chapter reading, next/previous list pages, offline reopening and long-series navigation on hardware. Keep metadata discovery distinct from readable/downloadable rights. Migrate Gutenberg to OPDS2 when available (XML planned sunset 2027). Test long vertical images separately before raising decoder limits.

**v0.5.0 - unified Library**: add a top-level destination with Continue, Favourites and Offline filters. Use stable media identities (kind, provider, provider ID; local file path for imported content). Index existing CBZs and ebooks in the active SD book directory, grouping manga chapters by series. Preserve Manga's saved/history files and Ani3DS's existing history/preferences; use adapters instead of replacing their formats. Add explicit favourites for both engines and import Gutenberg ID metadata and stable NovelFull series/chapter identities. The chooser/library must navigate into the correct engine after clean shutdown, not start both runtimes in one process. Validate offline listing and opening without network, duplicate titles, empty/missing files, and upgrade compatibility.

Preserve the inherited 3dslibris/GPL and MuPDF/AGPL notices and corresponding source in distributed releases. See `LICENSE`, `AUTHORS.md`, and `THIRD_PARTY_NOTICES.md`.

## Hardware checks for the polish release

- Start and pause an episode, scrub to both ends of the seek bar, change volume, subtitle size/position, and top-screen width, then return to Anime browsing.
- Verify skip markers, progress, downloaded episode playback, and bottom-screen sleep/wake.
- Return with B or START from each main mode; hold the return button briefly and release it. Confirm the chooser remains open with the previous selection highlighted.
- Switch Manga → Anime → Manga several times. Confirm saved chapters, resume position, anime history and settings remain intact.
- Test an unavailable or interrupted stream and confirm exiting the error remains possible. Report any restart using the diagnostic log and Luma dump.
