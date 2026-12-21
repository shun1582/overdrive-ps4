<div align="center">
  <img src="assets/icon-overdrive.png" width="94" alt="Overdrive Store icon">
  <h1>Overdrive Store for PS4</h1>
  <p>Browse games, search as you type, watch trailers and manage your own downloads with the PS4 controller.</p>
  <p><strong>v0.9.19 Alpha</strong> &nbsp; · &nbsp; PS4 homebrew &nbsp; · &nbsp; GPL-3.0-or-later</p>
  <p>
    <a href="https://github.com/shun1582/overdrive-ps4/releases/tag/v0.9.19-alpha"><img alt="Download alpha" src="https://img.shields.io/badge/Download%20alpha-0969da?style=for-the-badge"></a>
    <a href="https://github.com/shun1582/overdrive-ps4/releases"><img alt="All releases" src="https://img.shields.io/badge/All%20releases-334155?style=for-the-badge"></a>
    <a href="#install"><img alt="Install" src="https://img.shields.io/badge/Install-334155?style=for-the-badge"></a>
    <a href="#controller-guide"><img alt="Controls" src="https://img.shields.io/badge/Controls-334155?style=for-the-badge"></a>
    <a href="#build"><img alt="Build from source" src="https://img.shields.io/badge/Build%20from%20source-334155?style=for-the-badge"></a>
  </p>
</div>

![Discover with a featured game, five covers and View game selected](docs/discover.png)

> [!IMPORTANT]
> This is an independent homebrew alpha for compatible PS4 systems. The release has passed desktop checks and package validation. Testing on a physical PS4 is still pending. Back up existing app data before updating.

## What's inside

- **Discover** rotates featured games every six seconds. Press Down for curated shelves or R3 to save a favorite.
- **Browse** switches between a cover grid and a list. Filter by genre, region or availability and search by title or CUSA ID.
- **Game pages** bring together descriptions, screenshot galleries and playable trailers where available.
- **Downloads** keeps up to eight entries. Choose in-app transfers or send compatible jobs to PS4 Notifications.

## Screenshots

| Live search | Game details |
| --- | --- |
| ![Final Fantasy results beside the on-screen keyboard](docs/search.png) | ![God of War information with the Favorite button selected](docs/details.png) |

| Downloads | Settings |
| --- | --- |
| ![Download progress and a selected game's cover](docs/queue.png) | ![Download mode and contextual help](docs/settings.png) |

These 720p screenshots show v0.9.19 in the desktop renderer with sample data. Artwork, storage information and media availability vary by source and console.

## Install

1. Download the **public PKG** from the [alpha release](https://github.com/shun1582/overdrive-ps4/releases/tag/v0.9.19-alpha). The source ZIP is for developers.
2. Verify the file against the SHA-256 checksum in the release. On macOS, run `shasum -a 256 Overdrive-Store-0.9.19-public.pkg` in the download folder.
3. Install the PKG using your homebrew environment’s package installer and launch **Overdrive Store**.
4. Follow the guided tour, or press Circle to skip. Replay it from **Settings → Feature tour**.
5. Press **Up** from the first row to open the navigation bar, the left stick or D-pad to move, and Cross to open a section.

You can browse without an account. The public build includes catalog information and external media references. It contains no game packages, download sources or account sessions. Only add sources you trust and have permission to use.

## Alpha limitations

Console permissions can limit the installed library, storage readings and installer handoff. If a transfer finishes but installation fails, check the saved path in Downloads before retrying. Online artwork and trailers can change or become unavailable. Background transfers cannot use an in-app Archive.org session.

To report a problem, include the app version, firmware, steps to reproduce and the error code. [Keep private information out of reports](SECURITY.md).

## Add a catalog on PS4

After the first guided tour, or anytime under **Settings → Sources**, select one of these actions.

- **Add catalog URL** opens the PS4 keyboard. Enter an Archive.org item or collection URL, or a direct HTTPS link to a catalog JSON file. Up to three web catalogs can be saved.
- **Import from PS4** checks `/data/overdrive-ps4/source.json`. Start the console file server, transfer the file from your computer on a private network, then stop the server. Choose **Import source.json** on the console. Importing again replaces the local catalog after validation.

Archive.org accepts HTTPS links in the forms `archive.org/download/ID/`, `archive.org/details/ID` and `archive.org/metadata/ID`. Use the item address without a filename. Overdrive reads public file listings and matches top-level PKGs against the built-in library using a CUSA code or an unambiguous title and exact byte size. US, EU and JP tags narrow the matches. Ambiguous variants within one item are skipped. Matches use the catalog version. Availability in a listing does not guarantee access to a file.

An item can contain many files. For a collection of separate items, the app checks up to 24 direct software members in identifier order. For larger collections add individual item links. Each response must fit in 1 MiB and 65,536 JSON tokens. Nested collections are skipped.

Select any saved entry to refresh, disable, enable, edit or remove it. Refresh reads the URL or the file again. Sources are cached on the console across launches. For duplicate IDs the first enabled match wins, with the local file first. A failed update keeps the previous cache. Wait for active transfers to finish. If a change affects a queued package, finish it or clear that entry first. Removing a source leaves the original file in place.

Use **Browse → Triangle → Availability → Downloadable** to find matching titles. Overdrive matches existing CUSA IDs. New IDs outside the built-in library require a catalog update. The format is a plain JSON object with the following structure.

```json
{
  "CUSA09267": {
    "url": "https://example.invalid/sample.pkg",
    "size": 1234567,
    "version": "01.00"
  }
}
```

The example uses a nonfunctional URL. Use only trusted and authorized sources. Maximum file size is 1 MiB. Use ASCII URLs with percent encoding and the default HTTPS port. Catalog addresses can contain up to 255 characters, package URLs up to 511. Supply the exact size in bytes as an integer. Version is optional and accepts digits and periods. Do not add other fields, cookies, credentials or private tokens. Cache files are local, unencrypted and shared across PS4 profiles. Validation checks structure, not server availability.

The catalog is separate from your Archive.org login. Use **Settings → Archive.org → Sign in** and choose **Phone or browser**, **Email and password** or **Manual session file**. The login is available only for eligible Archive.org in-app downloads. Public catalog URL requests use no account cookies.

![Source manager with sample data](docs/sources.png)

## Controller guide

| Screen | Controls |
| --- | --- |
| Main pages | Move up to the top bar. Left and Right choose a section. Cross or Down opens it. Circle goes back. OPTIONS opens actions, including Exit. |
| Discover | Move right to select Favorite, then right again to browse featured games with Up and Down. Cross activates the highlighted button. Down opens collections. L1 and R1 page through a collection. |
| Browse | Move up from the first row to select Filters or change views. Square opens independent Search. R2 switches between grid and list. R3 toggles a favorite. |
| Search | Type to see live results. Move left from the first column to browse matches, then right to edit. Cross opens a result. R2 opens the system keyboard. Circle finishes. |
| Game details | Left and Right select actions. Cross activates them. Down moves to Media, then Description. Cross opens the selection. Up returns to the previous section. L2 switches to information. |
| Trailers | Select a trailer in Media and press Cross. Cross pauses or resumes. Left and Right seek ten seconds. Triangle restarts, Square mutes and Circle closes. |
| Downloads | Triangle pauses or resumes an in-app transfer. Square cancels or clears the selected entry. |
| Installed | L3 refreshes the console scan. Available information depends on the console environment. |

A failed screenshot is retried at alternate sizes. The gallery then skips that source and fills the gap from the same title. If no images remain, game information takes its place. Reopening the page retries the gallery. Local JPEGs and MP4s can be placed in `/data/overdrive-ps4/media/` using the title ID and a zero-based index, for example `CUSA07410-0.jpg`. Each title supports ten screenshots and three video slots.

Online trailers stream directly from their source through a 512 KiB memory buffer. No trailer file is saved. The source must report its size and support byte ranges for random access.

The ratings are offline snapshots. Only matched PS4 entries show scores. The build uses [PlayStation Games Info](https://www.kaggle.com/datasets/isaacmenard/playstation-games-info-2152025), [PlayStation Store data](https://www.kaggle.com/datasets/evgeny1928/playstation-games-info) and [Metacritic data](https://www.kaggle.com/datasets/deepcontractor/top-video-games-19952021-metacritic). See `tools/ratings.py` for the matching rules.

## Phone or browser sign-in

Use a trusted private network. Open Settings → Archive.org → Phone or browser. Scan the QR on your TV or enter the displayed HTTP address including port 9842 and type the code. The TV confirms the sign-in result. Circle cancels pairing. Each code expires after three minutes. The previous desktop companion is unnecessary and its UDP protocol is no longer supported.

The page sends one encrypted message to the PS4. Its code is delivered over HTTP, so someone who can modify local traffic could tamper with the page. Use the controller instead on untrusted networks. Keep QR codes, screenshots of active pairing screens and passwords private.

## Download modes

**In-app** keeps the app in charge of transfers and can use an Archive.org session. Keep Overdrive open. When a package is ready, check Downloads for the filename in `/data/pkg`. Use GoldHEN or another HEN's Debug Settings → Package Installer if available. Menu names and readable folders vary. A size and header check cannot establish package authenticity.

**PS4 background** hands the job to the system. Follow progress through PS4 Notifications. The system does not use your Overdrive login.

[Account setup and session precautions](Archive-session-guide.md) · [Reporting a problem](SECURITY.md)

## Build

For a desktop preview, install Python 3 and Clang with C++17 support. Run from the project root.

```sh
python3 tools/build.py preview
sh tools/check.sh
```

The preview writes PPM images under `dist/`. The test script uses AddressSanitizer and UndefinedBehaviorSanitizer. The generated catalog and font headers are included.

For PS4, install OpenOrbis 0.5.4 and Zig 0.13 separately. Set both paths for your machine.

```sh
export OO_PS4_TOOLCHAIN=/path/to/openorbis
export ZIG=/path/to/zig
python3 tools/build.py ps4
```

The output is in `dist/`. Title ID is `ODPS40001`. This build is v0.9.19 (console version `00.43`). Builds with this ID share app data. Back up your data before changing builds. A build without the previous sources may omit earlier queue entries.

### Optional build-time configuration for developers

To enable a download for an existing catalog ID, create a private JSON file outside the repository. The size must be the exact byte length. The example below is intentionally nonfunctional.

```json
{"CUSA09267": {"url": "https://example.invalid/sample.pkg", "size": 1234567}}
```

```sh
python3 tools/build.py ps4 --sources /path/to/local-packages.json
```

The build embeds these URLs in the executable. Keep the output private, avoid credentials in URLs and use a fresh checkout without `--sources` for a public build. The tracked catalog stays unchanged. For normal use, add sources directly in Settings instead.

## Credits and limitations

The source is distributed under [GPL-3.0-or-later](LICENSE). Third-party terms and credits are in [NOTICE.md](NOTICE.md). Network media and native services depend on connectivity and firmware. See the [release notes](RELEASE.md) for the hardware test checklist.
