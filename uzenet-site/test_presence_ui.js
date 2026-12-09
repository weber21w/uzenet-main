const {chromium} = require('playwright');
const fs = require('fs'), path = require('path'), assert = require('assert');

(async () => {
	const browser = await chromium.launch({channel:'msedge', headless:true});
	try{
		const page = await browser.newPage({viewport:{width:1280, height:1000}});
		const errors = [];
		page.on('pageerror', error => errors.push(error.message));
		let signedIn = false, hidden = false, unavailable = false, loginBody;
		let users = ['Alice', 'Bob', '<img src=x onerror=alert(1)>'];
		let heartbeats = 0;
		await page.route('http://test.local/**', async route => {
			const req = route.request(), url = new URL(req.url());
			const p = url.pathname;
			if(p === '/api/me') return route.fulfill({status:signedIn ? 200 : 401,
				json:{display_name:'Alice', permissions:[], csrf_token:'test-csrf', hide_online_status:hidden}});
			if(p === '/api/login'){
				loginBody = req.postDataJSON();
				signedIn = true; hidden = loginBody.hide_online_status;
				return route.fulfill({json:{display_name:'Alice'}});
			}
			if(p === '/api/presence'){
				if(req.method() === 'POST'){
					assert.equal(req.headers()['x-csrf-token'], 'test-csrf');
					heartbeats++;
					return route.fulfill({json:{ok:true}});
				}
				return route.fulfill({status:unavailable ? 503 : 200, json:{count:users.length, users, truncated:false}});
			}
			if(p === '/api/account/presence'){
				assert.equal(req.method(), 'PUT');
				assert.equal(req.headers()['x-csrf-token'], 'test-csrf');
				hidden = req.postDataJSON().hide_online_status;
				return route.fulfill({json:{hide_online_status:hidden}});
			}
			const mocks = {
				'/api/health':{services:{room:{status:'online'}}, bridge_up:true},
				'/api/scores':{}, '/api/device-codes':{devices:[]},
				'/api/account/timezone':{timezone:'UTC', timezones:['UTC']},
				'/api/account/development-certificates':{slots:[]},
				'/api/account/enrollment-invites':{invites:[]},
				'/api/account/highscores':{boards:[]}, '/api/account/elo':{games:[]}, '/api/lichess':{},
			};
			if(p in mocks) return route.fulfill({json:mocks[p]});
			const file = path.join(__dirname, p === '/' ? 'index.html' : p.slice(1));
			if(!fs.existsSync(file)) return route.fulfill({status:404, body:''});
			return route.fulfill({body:fs.readFileSync(file), contentType:file.endsWith('.html') ? 'text/html' : file.endsWith('.js') ? 'text/javascript' : 'text/css'});
		});
		await page.goto('http://test.local/');
		await page.waitForFunction(() => document.getElementById('onlineCount').textContent === '3 online');
		assert.equal(await page.locator('#onlineUsers img').count(), 0);
		assert.equal(await page.locator('#onlineUsers li').last().textContent(), users[2]);
		assert.equal(heartbeats, 0);
		users = ['Alice', 'Bob', 'D3thAdd3r'];
		await page.evaluate(() => window.dispatchEvent(new Event('uzenet-presence-changed')));
		await page.waitForFunction(() => document.getElementById('onlineUsers').textContent.includes('D3thAdd3r'));
		const output = path.join(__dirname, '../build/presence-20261025');
		await page.screenshot({path:path.join(output, 'home-desktop.png'), fullPage:true});
		await page.setViewportSize({width:390, height:844});
		assert(await page.evaluate(() => document.documentElement.scrollWidth <= innerWidth));
		await page.screenshot({path:path.join(output, 'home-mobile.png'), fullPage:true});
		unavailable = true;
		await page.evaluate(() => window.dispatchEvent(new Event('uzenet-presence-changed')));
		await page.waitForFunction(() => document.getElementById('onlineCount').textContent.includes('unavailable'));
		assert.equal(await page.locator('#onlineUsers li').count(), 0);
		unavailable = false; users = [];
		await page.evaluate(() => window.dispatchEvent(new Event('uzenet-presence-changed')));
		await page.waitForFunction(() => document.getElementById('onlineCount').textContent.includes('No users'));
		await page.fill('#loginName', 'Alice');
		await page.fill('#loginPassword', 'example-password');
		await page.check('#loginHideOnline');
		await page.click('#loginForm button[type=submit]');
		await page.waitForURL('**/account.html');
		await page.waitForSelector('#accountView:not(.hidden)');
		assert.equal(loginBody.hide_online_status, true);
		assert(await page.isChecked('#accountHideOnline'));
		await page.uncheck('#accountHideOnline');
		await page.click('#presenceForm button');
		await page.waitForFunction(() => document.getElementById('presenceMsg').textContent.includes('visible'));
		assert.equal(hidden, false);
		await page.check('#accountHideOnline');
		await page.click('#presenceForm button');
		await page.waitForFunction(() => document.getElementById('presenceMsg').textContent.includes('hidden'));
		assert.equal(hidden, true);
		assert(heartbeats > 0);
		assert.deepEqual(errors, []);
		console.log('PASS: presence UI, escaped names, mobile layout, failure/empty states, login and account privacy');
	}finally{ await browser.close(); }
})().catch(error => { console.error(error); process.exitCode = 1; });
