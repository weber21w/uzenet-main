/*
 * web2_chromium.cjs - Persistent Playwright Chromium worker for UzeNetBrowser v2.
 *
 * JSON-lines stdin/stdout protocol:
 *   {op:'init', width:384, height:256, allowLocal:false}
 *   {op:'load', url:'https://...'}
 *   {op:'click', x:120, y:80, button:'left'}
 *   {op:'scroll', dy:120}
 *   {op:'back'} | {op:'forward'} | {op:'reload'}
 *   {op:'type', text:'hello', submit:true}
 *   {op:'activate_link', id:'uze-1-0'}
 *   {op:'screenshot'}
 *   {op:'close'}
 *
 * Returns JSON containing {url, title, canBack, canForward, scrollPct,
 * inputFocused, inputValue, youtubeUrl, blocks:[...], png_b64:'...'}.
 */
'use strict';

const readline = require('readline');
const path = require('path');

let playwright = null;
for (const candidate of [
  process.env.UZE_PLAYWRIGHT_MODULE,
  'playwright',
  '/opt/uzenet/UzenetBrowser/server/node_modules/playwright',
  path.resolve(__dirname, '../../../UzenetBrowser/server/node_modules/playwright'),
  path.resolve(__dirname, '../../../build/browser-test-deps/node_modules/playwright'),
]) {
  if (!candidate) continue;
  try { playwright = require(candidate); break; } catch (_) {}
}

if (!playwright) {
  process.stdout.write(JSON.stringify({ error: 'Playwright unavailable' }) + '\n');
  process.exit(2);
}

let browser = null;
let context = null;
let page = null;
let snapshot = 0;
let allowLocal = false;
let viewW = 384;
let viewH = 256;

function isYouTubeWatchUrl(u) {
  if (!u || typeof u !== 'string') return '';
  try {
    const parsed = new URL(u);
    const host = parsed.hostname.toLowerCase();
    if (host === 'youtu.be' && parsed.pathname.length > 1) return u;
    if ((host === 'www.youtube.com' || host === 'm.youtube.com' || host === 'youtube.com') &&
        (parsed.pathname === '/watch' || parsed.pathname.startsWith('/shorts/'))) {
      return u;
    }
  } catch (_) {}
  return '';
}

function isBlockedHost(hostname) {
  if (allowLocal) return false;
  const h = (hostname || '').toLowerCase().replace(/^\[|\]$/g, '');
  if (!h || h === 'localhost' || h.endsWith('.localhost') || h.endsWith('.local')) return true;
  if (/^127\./.test(h) || /^10\./.test(h) || /^192\.168\./.test(h) || /^169\.254\./.test(h) || /^0\./.test(h)) return true;
  if (/^172\.(1[6-9]|2[0-9]|3[0-1])\./.test(h)) return true;
  if (h === '::1' || h.startsWith('fc') || h.startsWith('fd') || h.startsWith('fe80:')) return true;
  return false;
}

async function extractState(includePng) {
  const info = await page.evaluate(prefix => {
    const blocks = [];
    let counter = 0;
    let pending = '';
    let total = 0;
    function flush() {
      const t = pending.replace(/\s+/g, ' ').trim().slice(0, 2048);
      if (t) { blocks.push({ kind: 'text', text: t }); total += t.length; }
      pending = '';
    }
    function tagEl(el) {
      const id = prefix + (counter++);
      el.setAttribute('data-uze-id', id);
      return id;
    }
    function visit(el) {
      if (!el || blocks.length >= 600 || total >= 40000) return;
      if (el.nodeType === Node.TEXT_NODE) { pending += ' ' + el.textContent.slice(0, 2048); return; }
      if (el.nodeType !== Node.ELEMENT_NODE) return;
      const tag = el.tagName.toUpperCase();
      if (['SCRIPT', 'STYLE', 'NOSCRIPT', 'TEMPLATE', 'HEAD', 'SVG'].includes(tag)) return;
      const st = getComputedStyle(el);
      if (st.display === 'none' || st.visibility === 'hidden' || el.hidden) return;
      if (/^H[1-6]$/.test(tag)) {
        flush();
        const t = (el.innerText || '').replace(/\s+/g, ' ').trim().slice(0, 200);
        if (t) blocks.push({ kind: 'heading', text: t });
        return;
      }
      if (tag === 'A' && el.href) {
        flush();
        const label = (el.innerText || el.getAttribute('aria-label') || el.title || el.href).replace(/\s+/g, ' ').trim().slice(0, 120);
        if (label) blocks.push({ kind: 'link', id: tagEl(el), url: el.href, text: label });
        return;
      }
      if (tag === 'INPUT' || tag === 'TEXTAREA' || tag === 'SELECT') {
        if (el.type === 'hidden') return;
        flush();
        if (['submit', 'button', 'reset'].includes(el.type)) {
          blocks.push({ kind: 'button', id: tagEl(el), text: (el.value || el.type).slice(0, 40) });
        } else {
          blocks.push({
            kind: 'input', id: tagEl(el),
            text: (el.placeholder || el.getAttribute('aria-label') || el.name || 'input').slice(0, 40),
            value: (el.value || '').slice(0, 96)
          });
        }
        return;
      }
      if (tag === 'BUTTON') {
        flush();
        const label = (el.innerText || el.getAttribute('aria-label') || 'button').replace(/\s+/g, ' ').trim().slice(0, 48);
        if (label) blocks.push({ kind: 'button', id: tagEl(el), text: label });
        return;
      }
      const isBlock = ['block', 'flex', 'grid', 'list-item', 'table-row'].includes(st.display) || tag === 'BR';
      if (isBlock) flush();
      for (const ch of el.childNodes) visit(ch);
      if (isBlock) flush();
    }
    visit(document.body || document.documentElement);
    flush();

    const ae = document.activeElement;
    let inputFocused = false;
    let inputValue = '';
    if (ae && (ae.tagName === 'INPUT' || ae.tagName === 'TEXTAREA')) {
      const ty = (ae.type || 'text').toLowerCase();
      if (!['hidden', 'submit', 'button', 'checkbox', 'radio', 'reset'].includes(ty)) {
        inputFocused = true;
        inputValue = (ae.value || '').slice(0, 96);
      }
    }

    const docH = Math.max(1, (document.documentElement.scrollHeight || 1) - window.innerHeight);
    const scrollPct = Math.max(0, Math.min(100, Math.round((window.scrollY / docH) * 100)));
    return {
      url: location.href,
      title: (document.title || location.hostname || 'Page').slice(0, 80),
      scrollPct,
      inputFocused,
      inputValue,
      blocks
    };
  }, 'uze-' + (++snapshot) + '-');

  let png_b64 = '';
  if (includePng) {
    const raw = await page.screenshot({ type: 'png', fullPage: false, timeout: 8000 });
    png_b64 = raw.toString('base64');
  }
  return {
    ...info,
    youtubeUrl: isYouTubeWatchUrl(info.url),
    png_b64
  };
}

async function dispatch(cmd) {
  if (cmd.op === 'init') {
    viewW = cmd.width || 384;
    viewH = cmd.height || 256;
    allowLocal = Boolean(cmd.allowLocal);
    browser = await playwright.chromium.launch({
      headless: true,
      chromiumSandbox: true,
      args: [
        '--disable-background-networking',
        '--disable-component-update',
        '--disable-sync',
        '--disable-quic',
        '--force-webrtc-ip-handling-policy=disable_non_proxied_udp',
      ],
    });
    context = await browser.newContext({
      viewport: { width: viewW, height: viewH },
      deviceScaleFactor: 1,
      isMobile: true,
      hasTouch: true,
      acceptDownloads: false,
      serviceWorkers: 'block',
      userAgent: 'Mozilla/5.0 (Linux; Android 13; UzeNetBrowserV2) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/124.0 Mobile Safari/537.36',
    });
    await context.route('**/*', async route => {
      const u = route.request().url();
      if (!/^https?:\/\//i.test(u) && !/^data:image\//i.test(u)) return route.abort();
      if (/^https?:\/\//i.test(u)) {
        try {
          if (isBlockedHost(new URL(u).hostname)) return route.abort();
        } catch (_) { return route.abort(); }
      }
      return route.continue();
    });
    page = await context.newPage();
    page.setDefaultTimeout(10000);
    page.setDefaultNavigationTimeout(15000);
    page.on('dialog', d => d.dismiss().catch(() => {}));
    context.on('page', p => { if (p !== page) p.close().catch(() => {}); });
    return { ready: true };
  }

  if (cmd.op === 'load') {
    const u = String(cmd.url || '').trim();
    if (!/^https?:\/\//i.test(u)) throw new Error('Only HTTP(S) URLs allowed');
    if (isBlockedHost(new URL(u).hostname)) throw new Error('Blocked host');
    const yt = isYouTubeWatchUrl(u);
    if (yt) return { url: u, title: 'YouTube Video', youtubeUrl: yt, blocks: [], png_b64: '' };
    await page.goto(u, { waitUntil: 'domcontentloaded' });
    await page.waitForTimeout(250);
    return extractState(cmd.visual !== false);
  }

  if (cmd.op === 'click') {
    const x = Math.max(0, Math.min(viewW - 1, Number(cmd.x) || 0));
    const y = Math.max(0, Math.min(viewH - 1, Number(cmd.y) || 0));
    const btn = cmd.button === 'right' ? 'right' : 'left';
    // Check if clicking a YouTube link directly before navigating
    const hitHref = await page.evaluate(({ cx, cy }) => {
      const el = document.elementFromPoint(cx, cy);
      const a = el ? el.closest('a[href]') : null;
      return a ? a.href : '';
    }, { cx: x, cy: y });
    const yt = isYouTubeWatchUrl(hitHref);
    if (yt && btn === 'left') {
      return { url: hitHref, title: 'YouTube Video', youtubeUrl: yt, blocks: [], png_b64: '' };
    }
    await page.mouse.click(x, y, { button: btn });
    await page.waitForTimeout(280);
    return extractState(cmd.visual !== false);
  }

  if (cmd.op === 'activate_link') {
    const target = page.locator('[data-uze-id="' + String(cmd.id || '') + '"]');
    const tag = await target.evaluate(el => el.tagName.toUpperCase()).catch(() => '');
    if (tag === 'INPUT' || tag === 'TEXTAREA') {
      await target.focus();
      await page.waitForTimeout(60);
      return extractState(cmd.visual !== false);
    }
    const href = await target.evaluate(el => el.href || '').catch(() => '');
    const yt = isYouTubeWatchUrl(href);
    if (yt) return { url: href, title: 'YouTube Video', youtubeUrl: yt, blocks: [], png_b64: '' };
    await target.click({ noWaitAfter: true });
    await page.waitForTimeout(280);
    return extractState(cmd.visual !== false);
  }

  if (cmd.op === 'scroll') {
    const dy = Number(cmd.dy) || 0;
    await page.evaluate(d => window.scrollBy(0, d), dy);
    await page.waitForTimeout(120);
    return extractState(cmd.visual !== false);
  }

  if (cmd.op === 'type') {
    const text = String(cmd.text || '');
    await page.evaluate(val => {
      const ae = document.activeElement;
      if (ae && (ae.tagName === 'INPUT' || ae.tagName === 'TEXTAREA')) {
        ae.value = val;
        ae.dispatchEvent(new Event('input', { bubbles: true }));
        ae.dispatchEvent(new Event('change', { bubbles: true }));
      }
    }, text);
    if (cmd.submit) {
      await page.evaluate(() => {
        const ae = document.activeElement;
        if (ae && ae.form) ae.form.requestSubmit();
        else if (ae) ae.dispatchEvent(new KeyboardEvent('keydown', { key: 'Enter', bubbles: true }));
      });
      await page.waitForTimeout(350);
    } else {
      await page.waitForTimeout(100);
    }
    return extractState(cmd.visual !== false);
  }

  if (cmd.op === 'back') {
    await page.goBack({ waitUntil: 'domcontentloaded' }).catch(() => {});
    await page.waitForTimeout(200);
    return extractState(cmd.visual !== false);
  }

  if (cmd.op === 'forward') {
    await page.goForward({ waitUntil: 'domcontentloaded' }).catch(() => {});
    await page.waitForTimeout(200);
    return extractState(cmd.visual !== false);
  }

  if (cmd.op === 'reload') {
    await page.reload({ waitUntil: 'domcontentloaded' }).catch(() => {});
    await page.waitForTimeout(220);
    return extractState(cmd.visual !== false);
  }

  if (cmd.op === 'screenshot') {
    return extractState(true);
  }

  if (cmd.op === 'close') {
    if (browser) await browser.close();
    return { closed: true };
  }

  throw new Error('Unknown op: ' + cmd.op);
}

const rl = readline.createInterface({ input: process.stdin, crlfDelay: Infinity });
let chain = Promise.resolve();
rl.on('line', line => {
  if (!line.trim()) return;
  chain = chain.then(async () => {
    try {
      const res = await dispatch(JSON.parse(line));
      process.stdout.write(JSON.stringify(res) + '\n');
    } catch (err) {
      process.stdout.write(JSON.stringify({ error: String(err && err.message ? err.message : err).slice(0, 240) }) + '\n');
    }
  });
});
rl.on('close', () => chain.finally(() => browser && browser.close().catch(() => {})).finally(() => process.exit(0)));
