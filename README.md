# Furnished Farewell

**Mishka Midsummer · The Sims 2 · v0.7.1**  
**Programming languages** · [C (C11)](./furnished_farewell.c) and inline x86 assembly for the ASI · Python for tests and tooling · Bash for builds

[English](#english) · [Deutsch](#deutsch)

## English

When the last household leaves an ordinary residential lot, decide whether the next family will find it furnished or empty. The usual move-out payment still applies.

### Download · Windows x86

| Game edition | Executable version | Installation ZIP |
| --- | --- | --- |
| Ultimate Collection | 1.17.0.66 | **[Download UC](https://github.com/mishkamidsummer/FurnishedFarewell/releases/download/v0.7.1/FurnishedFarewell-0.7.1-UC.zip)** |
| EA App / Origin Legacy | 1.18.0.189 | **[Download EA / Origin Legacy](https://github.com/mishkamidsummer/FurnishedFarewell/releases/download/v0.7.1/FurnishedFarewell-0.7.1-EA-Legacy.zip)** |

**Steam Legacy is unsupported.** Pick one ZIP. GitHub’s automatic “Source code” archives are for development.

[Release notes](https://github.com/mishkamidsummer/FurnishedFarewell/releases/tag/v0.7.1) · [English INI](./MishkaMidsummer_FurnishedFarewell.ini) · [Source and offline tests](./FurnishedFarewell-0.7.1-Source.zip) · [SHA-256](./SHA256SUMS.txt)

<img src="./FurnishedFarewell-Classic.png" width="670" alt="Move-out dialog offering Keep furniture and Remove furniture">

*Classic dialog preview. Closing the window keeps the furniture.*

**Compatibility** · Mishka Midsummer reports that the mod works in game. Both editions passed the offline checks for this release. Back up your neighborhood before installing a new version.

## Installation

1. Exit the game. Pick one edition above. A working ASI loader is required separately.
2. Remove older copies of Furnished Farewell and competing KeepFurniture or diagnostic ASIs. Do not combine with another furniture-preservation fix or shrub.
3. Copy the **one ASI and one English INI** from the ZIP into the active ASI loader folder. Keep your existing per-lot furniture choices in Documents. The mod uses the game language for English and German prompts.

## Four themes

Edit `MishkaMidsummer_FurnishedFarewell.ini` to set the appearance of the move-out prompt. This file is separate from the entries in Documents and works independently of Genesis.

Change one line in the English INI beside the ASI files and restart the game. The same download includes all four themes. Any missing or unrecognized theme defaults to Classic. The setting is case-insensitive and affects only this mod’s dialogs.

```ini
[UI]
Theme=Classic
```

<details>
<summary>Compare all four themes</summary>

| `Classic` · original blue, default | `Starship` · dark |
| :---: | :---: |
| ![Classic blue dialog](./FurnishedFarewell-Classic.png) | ![Dark Starship dialog](./FurnishedFarewell-Starship.png) |
| **`Clean` · light** | **`Pink` · rose** |
| ![Light Clean dialog](./FurnishedFarewell-Clean.png) | ![Pink dialog](./FurnishedFarewell-Pink.png) |

*Layout previews from the compiled dialogs. Windows rendering and scaling can vary in game.*

</details>

## Moving out

On a recognized full move-out from an ordinary residential lot, **Keep furniture** leaves the home furnished. **Remove furniture** lets the game clear the furniture. Closing the prompt selects Keep. Recognized columns and windows, including diagonal sections, are protected in both modes. The additional ownable-car protection applies only to Keep. Custom content depends on recognized object identifiers or matching native categories.

The prompt follows the native payout. The mod does not add a second payment. The stored choice controls the corresponding cleanup and furnished valuation. Apartments, dorms, hotels, separate lot cleaners, clock resets and unrelated move-out changes are outside its scope.

Each full move-out asks again. The setting is stored by neighborhood ID and lot ID. A value of 1 means Keep and 2 means Remove.

| Edition | File under Documents |
| --- | --- |
| UC | MishkaMidsummer_FurnishedFarewell_FurnitureChoice.ini |
| EA App / Origin | MishkaMidsummer_FurnishedFarewell_EA_Legacy_FurnitureChoice.ini |

The two editions use separate files so identical IDs cannot overwrite each other's choices. On a write or verification error, Retry attempts to save the selection again. Cancel discards the new selection and continues the move-out with the stored mode shown in the warning. It cannot reverse the payout or cancel the move-out.

## Development

This build keeps the move-out logic of 0.7.0. The EA and UC builds use separate checks for their native interfaces. A failed initialization leaves the mod inactive. The diagnostic log is under %LOCALAPPDATA%.

The themes use the mod’s own Windows controls and colors. They need no extra UI download. MinHook and HDE notices are embedded in every ASI and included in the source. Font provenance is recorded in `FONT_PROVENANCE.txt`. No game executable, capture or save file is included.

Build with Zig 0.13.0 by running `bash build.sh` in the extracted source directory. The `out` folder contains one directory per edition. See `TESTING.md` for the offline tests, required local reference inputs and gameplay checklist.

## Deutsch

Wenn der letzte Haushalt aus einem normalen Wohngrundstück auszieht, entscheidest du, ob die Möbel im Haus bleiben. Die Auszahlung beim Auszug bleibt gleich. Schließt du das Fenster, bleiben die Möbel stehen. Beim nächsten vollständigen Auszug kannst du neu entscheiden. [Vorschau des Dialogs](./FurnishedFarewell-Classic.png)

**Installation**

1. Schließe das Spiel und sichere deine Nachbarschaft. Lade die [ZIP für deine Spielversion](#download--windows-x86) herunter. Unterstützt werden die Ultimate Collection und EA App / Origin Legacy. Steam Legacy wird nicht unterstützt.
2. Entferne ältere Versionen von Furnished Farewell und andere Mods, die beim Auszug die Möbel erhalten. Behalte deine gespeicherten Entscheidungen für die einzelnen Grundstücke im Dokumente-Ordner.
3. Entpacke die ASI und die INI in den Ordner deines ASI-Loaders. Die Dialoge folgen der Spielsprache.

Unter `[UI]` in `MishkaMidsummer_FurnishedFarewell.ini` kannst du zwischen [vier Designs](#four-themes) wählen. Nach einem Neustart gilt das gewählte Design.

---

> **AI disclosure** · AI generated all mod-specific code, tests and documentation. Mishka Midsummer designed the concept and specified the features. The third-party library and font are credited separately.
>
> **KI-Hinweis** · Der gesamte mod-spezifische Code, die Tests und die Dokumentation wurden mit KI erstellt. Konzept und Funktionsvorgaben stammen von Mishka Midsummer. Die verwendete Bibliothek und die Schrift sind separat ausgewiesen.
