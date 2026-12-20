# Manga3DS 0.1

A manga reader for Nintendo 3DS homebrew. Search on the console, stream pages into RAM, or save a chapter to the SD card for later. The interface is in Spanish. Tested on a New Nintendo 2DS XL.

[Download the 3DSX](https://github.com/comadrejarottingitself/Manga3DS/releases/download/v0.1/Manga3DS.3dsx) · [Release and checksums](https://github.com/comadrejarottingitself/Manga3DS/releases/tag/v0.1)

## Install with a QR code

Open [3dsDL](https://github.com/ankushKun/3dsDL) on your console, select **Scan QR Code**, check the destination folder and save Manga3DS.3dsx under `sdmc:/3ds/manga3ds/`. Open Homebrew Launcher and select Manga3DS.

<img src="QR.png" alt="Manga3DS v0.1 direct 3DSX download for 3dsDL" width="294">

Alternatively, extract the HBL ZIP to the root of your SD card. Use one installation method to avoid duplicate entries. This release runs from Homebrew Launcher. It does not install a HOME Menu title.

## Uso en español

En 3dsDL escanea el QR, selecciona la carpeta `/3ds/manga3ds/` y descarga el archivo. También puedes extraer el ZIP HBL en la raíz de la microSD. Abre Manga3DS desde Homebrew Launcher.

- Pulsa X para buscar. En la lista de capítulos, A abre en streaming e Y descarga.
- En Historial, A continúa la lectura e Y abre la lista de capítulos.
- En Ajustes puedes comprobar MangaKatana y MangaPill. Verde indica que terminó la prueba, amarillo que tardó seis segundos o más y rojo que falló una etapa.
- Si falla una fuente al reanudar, el lector intenta encontrar el mismo capítulo en la otra. Si no puede verificar el título o número, utiliza la búsqueda manual.

## Limitations and feedback

No manga is bundled. Use only material you are authorized to access. Providers can change or become unavailable. The speed of the first page depends on the network. The source check tests a sample title from your console. A failed check does not establish a global outage.

Please report your device, source, steps and expected result in Issues. Remove personal data from logs before sharing.

## Build

On Linux with devkitPro, devkitARM, the 3DS development tools and portlibs for FreeType, PNG, bzip2, curl, mbedTLS and zlib, set DEVKITPRO and DEVKITARM, add their tool directories to PATH and run `make -j4`. See the Makefile for the full dependency list. Build the default 3DSX target only. The inherited CIA templates use the upstream application ID and are not release targets.

The tested 0.1 binary is the AUDIT23 build and retains its RC description. Thanks to the teams behind 3DSLibriS, manga-cli and Ani3DS. See [authors](AUTHORS.md), [license](LICENSE), [third-party notices](THIRD_PARTY_NOTICES.md) and [licenses](LICENSES/).
