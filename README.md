# Manga3DS — 0.1.1 Alpha

[English](#english) | [Español](#español) | [Releases](https://github.com/comadrejarottingitself/Manga3DS/releases) | [Issues](https://github.com/comadrejarottingitself/Manga3DS/issues)

## English

Manga3DS is an experimental manga reader for Nintendo 3DS homebrew, built on 3DSLibriS and inspired by manga-cli and Ani3DS. Our goal is a responsive, console-native reading experience with low memory usage and optional offline downloads.

### Features
- Black interface with covers, search, history and saved series.
- MangaKatana and MangaPill source integration, source diagnostics and fallback when a matching chapter can be verified.
- RAM streaming, page prefetching and chapter prediction; downloads are optional.
- Local CBZ reading, chapter downloads and deletion, reading progress and resume.
- English and Spanish manga menus, selected on first launch and changeable under Settings > Language.

### Installation
Choose one format from Releases:
- **Manga3DS.cia**: copy to SD, install with FBI, then launch from HOME. Requires a homebrew-enabled console with custom firmware.
- **Manga3DS.3dsx**: place in `/3ds/manga3ds/` and launch through Homebrew Launcher. Alternatively extract the HBL ZIP to the SD root.

The original v0.1 QR below remains valid for the original Spanish-only 3DSX. For the bilingual update use the newer release assets.

<img src="QR.png" alt="Original v0.1 3DSX QR" width="294">

### Controls
X searches; L/R switch tabs; A opens; B goes back; Y downloads from the chapter list or opens chapters from history; X saves a series from the chapter list. START exits the manga menu. Follow on-screen prompts for context-specific actions.

### Alpha status and compatibility
The original build was tested only on New Nintendo 2DS XL. Other 3DS-family models are not confirmed compatible. The bilingual/HOME update requires additional hardware testing. Expect bugs, source outages, slow initial chapter loads and possible rendering issues. Source availability and performance depend on external providers and the network. The interface language does not translate manga content. Some inherited reader screens may still be in English.

### Contributing
We welcome pull requests, forks, bug fixes, performance improvements, accessibility improvements, UI changes and additional languages. To add a manga-menu language, start with `include/manga_language.inc` and the language selector in `source/manga.cpp`. Please keep storage keys and provider URLs independent of UI translations. Include the console model, reproduction steps and expected behavior in bug reports. Remove personal data from logs. Test on hardware where possible.

## Español

Manga3DS es un lector experimental de manga para Nintendo 3DS con homebrew, basado en 3DSLibriS e inspirado en manga-cli y Ani3DS. Buscamos una experiencia fluida, adaptada a la consola, con bajo consumo de memoria y descargas opcionales.

### Funciones
- Interfaz negra, carátulas, buscador, historial y series guardadas.
- MangaKatana y MangaPill, diagnóstico de fuentes y alternativa cuando se puede verificar el capítulo.
- Streaming en RAM, precarga de páginas y predicción de capítulos.
- Lectura CBZ local, descarga y eliminación de capítulos, progreso y reanudación.
- Menús de manga en español e inglés, seleccionables al iniciar y desde Ajustes > Idioma.

### Instalación
Descarga el formato que prefieras desde Releases. Instala la CIA con FBI para abrir desde HOME, o copia el 3DSX a `/3ds/manga3ds/` para abrir desde Homebrew Launcher. También puedes extraer el ZIP HBL en la raíz de la microSD. El QR anterior sigue apuntando a la versión original 0.1, solo en español.

### Controles
X busca; L/R cambian pestañas; A abre; B retrocede; Y descarga desde capítulos o abre capítulos desde historial; X guarda una serie desde capítulos. START sale del menú manga. Consulta las indicaciones de cada pantalla.

### Estado Alpha y compatibilidad
La versión original solo se ha probado en New Nintendo 2DS XL. No garantizamos compatibilidad con otros modelos. La actualización bilingüe y HOME necesita pruebas adicionales en consola. Puede haber errores, lentitud y fuentes no disponibles. El idioma no traduce el contenido del manga; algunas pantallas heredadas del lector pueden seguir en inglés.

### Colaboraciones
Estamos abiertos a modificaciones, forks, pull requests, correcciones, optimización, accesibilidad, mejoras de interfaz y nuevos idiomas. Consulta `include/manga_language.inc` y el selector de `source/manga.cpp`. No traduzcas claves de almacenamiento ni URLs. Para informar de errores indica modelo, pasos y resultado esperado; elimina datos personales de los logs.

## Build / Compilación
Linux, devkitPro, devkitARM, 3DS tools and portlibs (FreeType, PNG, bzip2, curl, mbedTLS, zlib). Run `bash compilar-home.sh` to build both formats. See Makefile for dependencies. The release script validates file headers and CIA title ID before publishing.

## Licenses / Licencias
No manga is bundled. Only access material you are authorized to use. No affiliation with Nintendo or external providers is implied. See [AUTHORS](AUTHORS.md), [LICENSE](LICENSE), [third-party notices](THIRD_PARTY_NOTICES.md) and [LICENSES](LICENSES/). Thanks to the upstream developers and community.
