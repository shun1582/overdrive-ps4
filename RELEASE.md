# Overdrive Store v0.9.26 Alpha

Discover now crops each banner once at the full width of the 720p interface. The artwork keeps its proportions all the way to the top and right edges.

Trailer playback now buffers a short lead of audio, preserves complete packets and processes sound before video. Native 720p trailers skip unnecessary scaling. With controls hidden, playback also skips an extra full-screen copy.

Since v0.9.19, game pages have gained a Media row, expandable descriptions and ratings where available. Browse remembers filters, and Archive.org sign-in supports a phone browser on a trusted local network.

## Install and explore

Download **Overdrive-Store-0.9.26-public.pkg**, compare its SHA-256 digest with **SHA256SUMS.txt**, and install it through your homebrew package installer. Back up prior app data first. The title ID is `ODPS40001` and the console version is `00.51`.

Move up to reach the top bar. Move with the D-pad or left stick, select with Cross and go back with Circle. The feature tour is available again in Settings.

This release ships without game packages, private catalogs or sign-in sessions. Browsing works without an account. For downloads, add an authorized catalog under **Settings → Sources**.

## What to test

- Discover’s six-second carousel, individual cover loading and animated menu focus
- Grid and list views, search, filters and favorites
- Screenshots, trailer playback and controller prompts
- Source refresh, download progress and persistence after restarting

## Known limitations

Desktop checks and PKG validation passed. Physical PS4 testing is pending. Installer handoff, storage reporting, the installed library, account persistence and playback performance may vary by console. Background transfers cannot use in-app credentials.

[Setup and controls](https://github.com/shun1582/overdrive-ps4#install) · [Privacy and bug reports](https://github.com/shun1582/overdrive-ps4/blob/main/SECURITY.md)
