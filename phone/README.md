The PS4 build embeds index.html and the prebuilt bundle.js. No external scripts or network dependencies load in the browser.

To rebuild the bundle from this directory, install @noble/ciphers 1.3.0, @noble/hashes 1.8.0 and esbuild 0.25.11 locally. Run `npx esbuild pair.js --bundle --minify --outfile=bundle.js`. Retain the dependency licenses. The QR encoder is Project Nayuki qrcodegen 1.8.0.
