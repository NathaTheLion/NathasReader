# Lion's Den - Alpha

A Nintendo 3DS homebrew manga/manhwa reader, ebook reader and anime player forked from [Manga3DS v0.1.1](https://github.com/comadrejarottingitself/Manga3DS/tree/v0.1.1), with the original layout, original source integration and a gold/black interface.

## Install and update

- [Latest CIA](https://github.com/NathaTheLion/NathasReader/releases/latest/download/LionDen.cia) | [Permanent FBI QR](https://github.com/NathaTheLion/NathasReader/releases/latest/download/LionDen-FBI-QR.png) | [Latest release](https://github.com/NathaTheLion/NathasReader/releases/latest)
- Install the updater-capable CIA (0.4.3 or later) once with FBI. On a fresh launch, Lion's Den checks for a newer release; press B to skip, or A to confirm downloading and installing an available update. From the launcher, SELECT or the Updates touch button checks again.
- The updater uses HTTPS, checks the exact download size, SHA-256 digest, expected title ID and version, and installs to SD. It will not uninstall the app. Keep the console charged; reopen from HOME after installation. If AM cannot install the running title, install the verified CIA at `/3ds/LionDen/LionDen-update.cia` using FBI. Homebrew Launcher users still update their 3DSX manually.
- Deployment: every push to this repository's main branch runs host tests, compiles, validates and publishes the next version. Failed builds do not replace the previous release. Run `deploy.cmd` from the local checkout to review, commit and push changes to the Lion's Den remote (never upstream). No manual release tag is needed. Releases remain experimental despite using GitHub's latest-release channel.

## Choose a mode

Tap Manga, Anime or Novels, or use Left/Right and A. B or START exits the launcher. On CIA, press START from a main browsing tab (or B on Home); in Anime, confirm the return dialog with A. Manga also has a Return to LionDen entry in Settings. Returning shows the chooser after normal cleanup, while choosing the next mode requests a fresh process via APT to isolate the two engines. If the relaunch does not carry the selection, choose the mode again from the launcher. Finish active downloads first. On 3DSX, exit and reopen to change modes. Anime uses [ani3ds by affemitwaffe091](https://github.com/affemitwaffe091/ani3ds/tree/e037ae1e366cc69cb26f0890488bf260061e960c) and requires a New 3DS, New 3DS XL or New 2DS XL. Its settings and downloads use the existing ani3ds SD directory. Old models offer Manga and Novels. This experimental build uses the same Title ID as Natha's Reader and updates it in place. Back up your SD data before testing.

### v0.4.2 reading controls and layout

- EPUB/TXT and other reflowable books share Manga's Left/Right page controls. B returns to the previous menu (START is also supported); A opens the page picker, SELECT opens settings, Y bookmarks and X cycles the reading colors (or returns from an inline jump). L/R adjust text size via settings; press B to apply the reflow. PDF uses Left/Right, B and L/R zoom like Manga.
- In a text book, SELECT > **reading layout** cycles Vertical (dual reading), Horizontal (dual reading), and Top screen only. Press B to apply. Top screen only repaginates for the 400x240 top screen, with a matching black/gold touch panel, page jump, settings, and progress on the bottom screen. Existing layouts remain selected on upgrade; the new preference is persisted. Reflow may shift page numbers and saved bookmarks approximately, so select a layout while the book is open to use the reader's progress remapping.
- NovelFull uses canonical first-page URLs and recognizes alternate title heading markup and main catalog containers. The app now distinguishes an HTTP/network failure from a response without recognized title entries. The live source still requires real-console verification.

### v0.4.1 Novels

- The Books mode is now **Novels**, with NovelFull as the primary title-search and popularity catalog. Select Popular novels or Search NovelFull, then select a title and chapter. Chapter indexes are loaded in pages; use the page navigation entries or jump to a chapter-list page.
- A selected chapter is converted into plain UTF-8 text and saved individually as a local TXT file, then opened in the native 3DSLibris reader. No third-party chapter content is bundled in Lion's Den. Only access and save titles you are authorized to read. Images, rich HTML formatting and batch downloads are not supported by this adapter.
- Press B (or START) to return from a chapter to its chapter list. Continue remembers the most recently selected NovelFull chapter, while Offline novels / books lists the cached chapters and imported local documents. Existing files, reader settings and the installed title ID remain unchanged.
- Gutenberg remains a secondary classics catalog. Its EPUB acquisition-feed parser now accepts versioned Gutenberg URNs as well as search-result URLs, and merges alternate format entries for the same title. This addresses a likely cause of the reported missing EPUB links. Actual downloads still require testing.
- Host fixtures exercise popular-list browsing, chapter extraction, caching, reopening offline, persisted continue data, pagination and the Gutenberg format-variant regression. Live NovelFull response compatibility, network access and real-console reading require verification.

### v0.4.0 Books and Manhwa

- Books has its own black-and-gold launcher entry on Old/New 3DS. Search Project Gutenberg by title or author through its official [OPDS catalog](https://www.gutenberg.org/ebooks/offline_catalogs). Select a result, then download and read its EPUB. Downloads can be cancelled with B, are streamed to a temporary SD file (64 MiB limit), and must pass basic EPUB archive checks before becoming visible offline.
- **Downloaded / imported books** lists the existing reader-supported text/ebook formats (e.g. DRM-free EPUB, TXT, PDF, FB2, MOBI, RTF, DOCX and ODT) in the root of the existing manga3ds/book directory. Copy your own light novels there. The native 3DSLibris reader provides page navigation, text settings and bookmarks; START returns from reading to Books, then B returns to the chooser on CIA.
- In Manga, open the Search tab and press Y or tap **Manhwa** to browse the existing MangaKatana manhwa category. Use the same chapters, streaming and download flow as manga.
- In the CBZ reader, Y selects the closest safe width-fitting zoom preset and moves to the top of the current image. This is a shortcut for vertical strips, not full continuous scrolling; very long images are subject to existing image dimension and zoom limits. A returns to whole-page fit.
- Gutenberg supplies public-domain and other authorized titles. Check rights in your location. Modern novel discovery was added in v0.4.1; a unified Library of favourites, progress and offline reading is planned separately. Gutenberg plans to retire its XML OPDS catalog in 2027, so future catalog migration is also required.
- Host tests cover navigation, width-fit calculation, and catalog parsing; live provider and real-console tests are still required.

### v0.3.5 playback and integration polish

- The graphical bottom-screen playback panel now shares the Lion's Den black-and-gold theme. Charging and low battery retain distinct status colors; OP/ED ranges use amber and ivory markers.
- Playback panel rectangles are clipped to the framebuffer, and invalid or extreme playback times cannot generate out-of-range timeline coordinates. No video decoder, subtitle rendering, or network code was changed.
- Returning to the CIA chooser now skips the startup animation, highlights the mode just left, and waits for the return gesture to be released before accepting another selection. The initial splash clears both bottom buffers. Fresh-process mode isolation remains in place.
- Ebook mode research: [integration and Books roadmap](docs/LIONDEN_INTEGRATION.md). These changes require real-console regression testing.

### v0.3.4 branding

- The HOME Menu and Homebrew Launcher show the name **Lion's Den** with an original geometric gold lion icon. The CIA also includes a matching banner. The binary filenames, Title ID, and SD paths remain unchanged to preserve upgrades and stored data.
- The launcher, Manga and Anime share a black-and-gold palette and lion emblem. Anime uses gold selections, black text on gold, warm neutral panels, and retains red/green status indicators. The classic interface and playback console use the closest console yellow.
- Playback and return-to-menu navigation were confirmed working on real hardware in v0.3.3; HOME Menu branding and the Anime browsing theme were approved in v0.3.4.

### v0.3.3 hardware verification

- The CIA requests kernel release 2.44, matching upstream Ani3DS and selecting the modern LINEAR memory mapping for MVD. The packaging validator checks the binary kernel capability descriptor; playback rejects legacy mappings before initializing MVD.
- The CIA requests the MVD video decoder system-module dependency used by upstream Ani3DS. Packaging checks the actual NCCH exheader for it.
- The player initializes its own graphics after LionDen releases the launcher's graphics.
- Navigation back to the chooser was confirmed on real hardware in v0.3.2, and the MVD playback fix was confirmed in v0.3.3. If playback causes a system restart, copy `/3ds/LionDen/diagnostics.log` from the SD card and save the Luma crash dump. The log contains playback and navigation stage markers (no stream URLs or titles). Also try the standalone Ani3DS v0.4.0 CIA with the same playback settings to distinguish integration faults from upstream ones.

The build script fetches pinned ani3ds and FFmpeg sources and compiles both into LionDen. The release source archive includes both original source archives in .lionden for rebuilding. See the included ani3ds LICENSE (GPLv3), disclaimer.md and FFmpeg COPYING files. Building also requires curl, pkg-config and the 3ds-libjpeg-turbo portlib.

## Manga features
- v0.2.1: Download confirmation shows estimated additional size, available SD space, and the number of chapters still needed. Size checks use bounded HTTP metadata samples (not image downloads); estimates can be inaccurate or unknown if sources omit image lengths. A full-series estimate samples up to three missing chapters. B cancels before any files are written.
- v0.2.1: Experimental Old 3DS/2DS background reading of online and local CBZ chapters, using a single worker and at most one speculative next page. Preloading is skipped at high render detail or low memory. New 3DS streaming retains its wider prefetch window. Real-console testing is still needed.
- From a series' chapter list, press Y (or tap Download) to choose **Download chapter** or **Download entire series**. All available chapters are written as separate CBZ files, in chapter order. Press B to cancel. Retry the full download to skip existing files and finish the remainder. A source error stops the batch instead of endlessly retrying.
- Browser-style zoom levels relative to full-page fit: 100%, 110%, 125%, 150%, 175%, 200%, 225%, 250%, 300%, 350%, 400%.
- Switch the top screen between 400px and 800px wide mode with X (where the hardware supports it). Wide streaming mode requests higher-detail page bitmaps, with a bounded maximum size.
- Revised reader controls and pan clamping; the bottom HUD shows the zoom percentage and screen mode.

## Reader controls
| Button | Action |
| --- | --- |
| D-pad left / right | Previous / next page (also crosses chapter boundaries when indexed) |
| L / R | Zoom out / in |
| A | Fit whole page |
| Y | Approximate fit width and jump to top of image |
| X | Toggle 400px / 800px mode |
| Circle Pad / C-Stick | Pan while zoomed |
| Touchscreen | Reposition using page preview |
| B or START | Back to library |
| SELECT | Settings |

## Install
- `LionDen.cia`: install through FBI. On a public release, scan `LionDen-FBI-QR.png` with FBI > Remote Install > Scan QR Code.
- `LionDen.3dsx`: place under `/3ds/LionDen/` and use Homebrew Launcher. Alternatively extract `LionDen-HBL.zip` to the SD root.
- The fork reuses Manga3DS's existing SD data paths (`/3ds/manga3ds` or `/config/manga3ds`) intentionally, so downloaded chapters, history, and preferences are available. Back up these directories before testing.
- CIA Title ID: `000400000F7B1900` (distinct from Manga3DS; check for any unrelated installed title with that ID before installing).

## Build and release
Linux devkitPro/devkitARM (3DS tools, curl, mbedTLS, FreeType, libpng, bzip2 and zlib), makerom and bannertool. Run `bash compilar-home.sh` to compile the CIA and 3DSX. The GitHub Actions workflow builds both, validates their headers and archives the exact corresponding source. Manually run it for an artifact-only build, or push a `lionden-v*` tag to create an alpha release, including a direct-CIA QR. The installation QR requires a publicly reachable release URL.

## Testing and licensing
This is experimental and needs testing on real hardware. Binaries are not guaranteed compatible with every 3DS model. Source availability and page image quality depend on external providers. Only use material you are authorized to download or read. No manga is bundled.

All original attribution and licenses are preserved. See [AUTHORS.md](AUTHORS.md), [LICENSE](LICENSE), [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md), [LICENSES](LICENSES/) and [original README](docs/UPSTREAM_README.md). The combined work is AGPL-3.0-or-later; provide corresponding source when redistributing binaries.
