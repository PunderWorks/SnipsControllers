# Vendored browser dependencies

Third-party libraries the firmware installer loads, committed here and served from the same site
instead of a CDN, so the installer has no runtime dependency on anything but its own Pages site.
The same files and versions as Amidala's installer (`wizard/firmware-installer/vendor/` there).

| Path | Library | Version | License | Upstream source |
|------|---------|---------|---------|-----------------|
| `esptool-js/esptool-js-0.4.7.bundle.js` | [esptool-js](https://github.com/espressif/esptool-js) | 0.4.7 | Apache-2.0 | `https://unpkg.com/esptool-js@0.4.7/bundle.js` |
| `crypto-js/crypto-js-4.2.0.min.js` | [crypto-js](https://github.com/brix/crypto-js) | 4.2.0 | MIT | `https://cdnjs.cloudflare.com/ajax/libs/crypto-js/4.2.0/crypto-js.min.js` |

Both are byte-for-byte the upstream files. `esptool-js-0.4.7.bundle.js` is esptool-js's self-contained
ESM bundle (pako and every chip's ROM stub inlined, no dynamic imports or fetches). It exports `ESPLoader`
and `Transport`, which [`../flasher.js`](../flasher.js) uses. For the ESP32-S3's USB Serial/JTAG port it
resets the chip into its bootloader on its own. CryptoJS provides the MD5 that esptool-js verifies each
write with.

## Updating a version

1. Download the new pinned build:
   ```
   curl -L https://unpkg.com/esptool-js@<ver>/bundle.js -o esptool-js/esptool-js-<ver>.bundle.js
   ```
2. Check it's self-contained. This must print nothing:
   ```
   grep -aoE 'import\(|require\("|from"[^.]' esptool-js/esptool-js-<ver>.bundle.js
   ```
3. Update `ESPTOOL_SRC` or `CRYPTOJS_SRC` at the top of `../flasher.js` and the table above.
4. Remove the old file.
