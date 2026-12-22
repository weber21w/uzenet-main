/* Check the distributed single-file ROM against the public browser emulator.
 * Usage: node tools/check_web_sample_audio.cjs ROM symbols.json output-directory
 * symbols.json maps AVR symbol names to byte addresses (avr-nm addresses work).
 * Uses a fresh browser profile and the site's default peripheral/SD settings.
 */
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const crypto = require('node:crypto');
const {chromium} = require(process.env.PLAYWRIGHT_MODULE ||
  path.resolve(__dirname, '../../../build/browser-test-deps/node_modules/playwright'));

(async () => {
  const [romPath, symbolsPath, outputPath] = process.argv.slice(2);
  assert(romPath && symbolsPath && outputPath,
    'Provide ROM, symbols.json and output directory');
  const rom = fs.readFileSync(romPath);
  const symbols = JSON.parse(fs.readFileSync(symbolsPath, 'utf8'));
  for (const name of ['joust_audio_status', 'joust_audio_enabled'])
    assert(Number.isInteger(symbols[name]), 'Missing symbol: ' + name);
  assert.equal(rom[0x199], 2, '128 KB SPI RAM hint');
  assert.equal(rom[0x19a], 3, 'Fast SD timing hint');
  assert.equal(rom.indexOf(Buffer.from('JOUST4\0\3')), 61952,
    'Pack must be appended at the standard dependency offset');
  assert.equal(rom.readUInt32LE(0x195), rom.length - 61952,
    'Dependency length must cover the complete appended pack');
  fs.mkdirSync(outputPath, {recursive: true});
  const browser = await chromium.launch({channel: 'msedge', headless: true,
    args: ['--mute-audio']});
  const page = await browser.newPage();
  const errors = [];
  page.on('pageerror', e => errors.push(e.message));
  try {
    await page.goto(process.env.JOUST_WEB_URL || 'https://uzenet.us/try/');
    await page.waitForFunction(() => typeof Module !== 'undefined' && Module.ready,
      null, {timeout: 60000});
    const config = await page.evaluate(() => Module.FS.readFile('/user/config.cfg',
      {encoding: 'utf8'}).split('\n').filter(line =>
        /^(ResidentBootloader|SdTimingPreset|SpiRamPagesMode)=/.test(line)));
    // Upload only the UZE. No SD sidecar or speed/config override is installed.
    await page.locator('#rom').setInputFiles(path.resolve(romPath));
    const state = await page.evaluate(async ({symbols, filename}) => {
      const transitions = [];
      const deadline = performance.now() + 45000;
      let previous = '';
      while (performance.now() < deadline) {
        const status = Module._web_read_sram(symbols.joust_audio_status & 4095);
        const backend = Module._web_read_sram(symbols.joust_audio_enabled & 4095);
        const value = `${status}/${backend}`;
        if (value !== previous) {
          transitions.push({status, backend}); previous = value;
        }
        if (backend) {
          const data = Module.FS.readFile('/user/roms/' + filename);
          const digest = new Uint8Array(await crypto.subtle.digest('SHA-256', data));
          return {status, backend, transitions, bytes: data.length,
            sha256: Array.from(digest, b => b.toString(16).padStart(2, '0')).join(''),
            sidecars: Module.FS.readdir('/user/roms').filter(n => /\.sfx$/i.test(n))};
        }
        await new Promise(resolve => setTimeout(resolve, 30));
      }
      throw new Error('Audio startup timed out: ' + JSON.stringify(transitions));
    }, {symbols, filename: path.basename(romPath)});
    const result = {config, ...state, errors};
    fs.writeFileSync(path.join(outputPath, 'web-sample-audio.json'),
      JSON.stringify(result, null, 2) + '\n');
    await page.screenshot({path: path.join(outputPath, 'web-sample-audio.png')});
    assert.equal(state.sha256, crypto.createHash('sha256').update(rom).digest('hex'));
    assert.equal(state.bytes, rom.length);
    assert.deepEqual(state.sidecars, []);
    assert.equal(state.backend, 1, 'Appended samples must load with default settings');
    assert.equal(state.status, 0, 'Sample loader must complete successfully');
    assert.deepEqual(errors, []);
    console.log(JSON.stringify(result));
  } finally {
    await browser.close();
  }
})().catch(error => { console.error(error); process.exitCode = 1; });
