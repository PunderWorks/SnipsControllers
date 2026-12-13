// flasher.js: Web Serial flashing for the Snips firmware installer.
//
// Writes the build's images (manifest.json, made by
// scripts/installer_manifest.py) at their own offsets with esptool-js
// (vendored, see vendor/README.md). Not one merged image from 0x0: that would
// also overwrite NVS between the partition table and the app, and with it the
// controller's droids, calibration and settings.
//
// Adapted from Amidala's wizard/firmware-installer/flasher.js.

'use strict';

// Resolved against this script's own URL, so it works under the Pages subpath.
const _VENDOR_BASE = (() => {
  try {
    const src = document.currentScript && document.currentScript.src;
    if (src) return new URL('vendor/', src).href;
  } catch (_) { /* fall through */ }
  return './vendor/';
})();
const ESPTOOL_SRC = _VENDOR_BASE + 'esptool-js/esptool-js-0.4.7.bundle.js';
const CRYPTOJS_SRC = _VENDOR_BASE + 'crypto-js/crypto-js-4.2.0.min.js';

function loadScript(src) {
  return new Promise((resolve, reject) => {
    if (document.querySelector(`script[src="${src}"]`)) { resolve(); return; }
    const s = document.createElement('script');
    s.src = src;
    s.onload = resolve;
    s.onerror = () => reject(new Error(`Failed to load ${src}`));
    document.head.appendChild(s);
  });
}

// esptool-js takes flash data as a Latin1 string.
function bufToLatin1(buf) {
  const u8 = new Uint8Array(buf);
  let s = '';
  const CHUNK = 65536;  // keeps apply() under the argument limit
  for (let i = 0; i < u8.length; i += CHUNK) {
    s += String.fromCharCode.apply(null, u8.subarray(i, i + CHUNK));
  }
  return s;
}

async function detectFlashSizeMB(loader) {
  try {
    const kb = await loader.getFlashSize();
    if (Number.isFinite(kb) && kb > 0) return kb / 1024;
  } catch (_) { /* fall through to the flash ID */ }
  try {
    const id = await loader.readFlashId();
    const sizeId = (id >> 16) & 0xff;  // log2 of the size in bytes
    if (sizeId >= 0x12 && sizeId <= 0x19) return (1 << sizeId) / (1024 * 1024);
  } catch (_) { /* unknown */ }
  return null;
}

const BOOT_HELP =
  'If it still won\'t connect: switch the controller off, hold the BOOT ' +
  'button on the board (inside the shell) while pressing the power button, ' +
  'then try again.';

// port:      a SerialPort from navigator.serial.requestPort(), not yet open.
// manifest:  manifest.json.
// images:    one ArrayBuffer per manifest.parts entry, in the same order.
// callbacks: { onProgress(written, total), onLog(msg), onStatus(msg) }
// Throws on failure.
async function flashFirmware(port, manifest, images, { onProgress, onLog, onStatus }) {
  onStatus('Loading the flash tool…');
  try {
    await loadScript(CRYPTOJS_SRC);
  } catch (e) {
    throw new Error(`Could not load CryptoJS. Try a hard refresh.\n${e.message}`);
  }
  let ESPLoader, Transport;
  try {
    ({ ESPLoader, Transport } = await import(ESPTOOL_SRC));
  } catch (e) {
    throw new Error(`Could not load esptool-js. Try a hard refresh.\n${e.message}`);
  }

  const terminal = {
    clean: () => {},
    writeLine: (msg) => { if (msg && msg.trim()) onLog(`[esptool] ${msg.trim()}`); },
    write: (msg) => { if (msg && msg.trim()) onLog(`[esptool] ${msg.trim()}`); },
  };
  const transport = new Transport(port, false);
  const loader = new ESPLoader({
    transport,
    baudrate: 460800,
    romBaudrate: 115200,
    enableTracing: false,
    terminal,
  });
  const disconnect = async () => { try { await transport.disconnect(); } catch (_) {} };

  // The S3's USB Serial/JTAG port lets esptool-js reset the chip into its
  // bootloader itself; the power latch stays held through that reset.
  onStatus('Connecting to the controller…');
  let chip;
  try {
    chip = await loader.main();
  } catch (e) {
    await disconnect();
    throw new Error(
      `Could not connect to the controller: ${e.message}\n\n` +
      'Close anything else using it (a serial monitor, another installer tab) ' +
      'and make sure the controller is switched on.\n' + BOOT_HELP);
  }
  onLog(`Chip: ${chip}`);

  const chipName = (loader.chip && loader.chip.CHIP_NAME) || String(chip || '');
  if (!/ESP32[-_]?S3/i.test(chipName)) {
    await disconnect();
    throw new Error(`This is a "${chipName}", not a Snips controller (ESP32-S3). Nothing was written.`);
  }

  const flashMB = await detectFlashSizeMB(loader);
  if (flashMB !== manifest.flashSizeMB) {
    await disconnect();
    throw new Error(
      flashMB
        ? `This board has ${flashMB} MB of flash, but Snips firmware is built for ` +
          `${manifest.flashSizeMB} MB. Nothing was written.`
        : 'Could not read the flash size, so nothing was written. Try again.');
  }
  onLog(`Flash: ${flashMB} MB`);

  const total = images.reduce((sum, buf) => sum + buf.byteLength, 0);
  const before = [];
  images.reduce((sum, buf) => { before.push(sum); return sum + buf.byteLength; }, 0);
  const fileArray = manifest.parts.map((part, i) => {
    onLog(`${part.name}: ${Math.round(images[i].byteLength / 1024)} KB at 0x${part.offset.toString(16)}`);
    return { data: bufToLatin1(images[i]), address: part.offset };
  });

  onStatus('Installing…');
  onLog('Do not unplug the controller until it finishes.');
  const write = () => loader.writeFlash({
    fileArray,
    flashSize: 'keep',
    flashMode: 'keep',
    flashFreq: 'keep',
    eraseAll: false,
    compress: true,
    reportProgress: (fileIndex, written) => onProgress(before[fileIndex] + written, total),
    calculateMD5Hash: (img) => CryptoJS.MD5(CryptoJS.enc.Latin1.parse(img)).toString(),
  });
  onProgress(0, total);
  try {
    await write();
  } catch (e1) {
    onLog(`Write failed (${e1.message || e1}), trying once more…`);
    onProgress(0, total);
    try {
      await write();
    } catch (e2) {
      await disconnect();
      throw new Error(`Install failed: ${e2.message}\n\n${BOOT_HELP}`);
    }
  }

  onStatus('Restarting…');
  onProgress(total, total);
  // 0.4.7's reset after flashing (an RTS pulse, which the USB Serial/JTAG
  // port turns into a chip reset). It has no afterFlash().
  try { await loader.hardReset(); } catch (_) {}
  await disconnect();
  onLog('Done. The controller is restarting.');
}
