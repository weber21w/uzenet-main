/* Web UzeSpy: the UzeNet lobby (chat + rooms) over the browser bridge's uzespy-v1 mode. */
(() => {
	const $ = id => document.getElementById(id);
	const CHANNELS = 8, HISTORY = 300, MAX_TEXT = 240, ROOM_REFRESH_MS = 10000;
	// Classic RSVP rooms: open/armed/running. Relay matches: waiting/joinable/starting/full/playing.
	const STATE_ORDER = {open:0, waiting:0, joinable:1, armed:2, starting:2, full:3, running:4, playing:4};
	const STATE_TEXT = {open:"Waiting for players", waiting:"Waiting for players", joinable:"Drop-in open",
		armed:"Starting", starting:"Starting", full:"Full", running:"In progress", playing:"In progress"};
	const STATE_CLASS = {open:"open", waiting:"open", joinable:"open", armed:"armed", starting:"armed",
		full:"running", running:"running", playing:"running"};
	const FLAG_TEXT = {public:"Public", late_join:"Late join", start_on_min:"Starts at minimum"};
	const s = {
		me:null, uid:null, ws:null, chan:0, tab:"chat", connected:false,
		logs:Array.from({length:CHANNELS}, () => []), unread:Array(CHANNELS).fill(0), unseen:0,
		titles:{}, retry:0, retryTimer:null, roomsTimer:null, rooms:{classic:null, relay:null}, roomsDenied:{},
	};

	async function api(path){
		const response = await fetch(path, {credentials:"same-origin", cache:"no-store"});
		if(!response.ok){ const error = new Error(`HTTP ${response.status}`); error.status = response.status; throw error; }
		return response.json();
	}
	function el(tag, className, text){
		const node = document.createElement(tag);
		if(className) node.className = className;
		if(text !== undefined) node.textContent = text;
		return node;
	}
	function setStatus(text, kind){
		const pill = $("status");
		pill.textContent = text;
		pill.classList.toggle("ok", kind === "ok");
		pill.classList.toggle("bad", kind === "bad");
	}
	function nameColor(uid){ return `hsl(${(uid * 47) % 360} 70% 74%)`; }
	function channelName(chan){ return chan ? `Channel ${chan}` : "Lobby"; }

	/* ---------- chat ---------- */
	function renderChannels(){
		const box = $("channels");
		box.replaceChildren(...Array.from({length:CHANNELS}, (_, chan) => {
			const button = el("button", "channel", channelName(chan));
			button.type = "button";
			button.setAttribute("aria-pressed", String(chan === s.chan));
			if(s.unread[chan] && chan !== s.chan) button.append(el("span", "badge", String(s.unread[chan])));
			button.addEventListener("click", () => selectChannel(chan));
			return button;
		}));
	}
	function lineNode(entry){
		const item = el("li", entry.kind === "system" ? "system" : entry.uid === s.uid ? "mine" : "");
		const when = el("time", "when", entry.at.toLocaleTimeString([], {hour:"2-digit", minute:"2-digit"}));
		when.dateTime = entry.at.toISOString();
		item.append(when);
		if(entry.kind === "system"){ item.append(document.createTextNode(entry.text)); return item; }
		const who = el("span", "who", entry.name);
		who.style.color = nameColor(entry.uid);
		item.append(who, document.createTextNode(entry.text));
		return item;
	}
	function renderLog(){
		const log = $("chatLog");
		const lines = s.logs[s.chan];
		if(!lines.length){
			log.replaceChildren(el("li", "empty", s.chan ? `Nobody has said anything in ${channelName(s.chan)} yet.` : "No messages yet. Say hello!"));
		}else log.replaceChildren(...lines.map(lineNode));
		log.scrollTop = log.scrollHeight;
	}
	function addLine(chan, entry){
		const lines = s.logs[chan];
		lines.push(entry);
		if(lines.length > HISTORY) lines.shift();
		if(chan !== s.chan){ s.unread[chan]++; renderChannels(); }
		else{
			const log = $("chatLog");
			const atBottom = log.scrollHeight - log.scrollTop - log.clientHeight < 40;
			if(log.querySelector(".empty")) log.replaceChildren();
			log.append(lineNode(entry));
			while(log.children.length > HISTORY) log.firstChild.remove();
			if(atBottom || entry.uid === s.uid) log.scrollTop = log.scrollHeight;
		}
		if(s.tab !== "chat" && entry.kind !== "system"){ s.unseen++; showBadge("chatBadge", s.unseen); }
	}
	function system(text){ addLine(s.chan, {kind:"system", text, at:new Date()}); }
	function selectChannel(chan){
		s.chan = chan; s.unread[chan] = 0;
		renderChannels(); renderLog();
		$("chatText").placeholder = chan ? `Message ${channelName(chan)}` : "Say something to the lobby";
	}
	function updateCount(){ $("chatCount").textContent = `${$("chatText").value.length}/${MAX_TEXT}`; }
	function send(event){
		event.preventDefault();
		const input = $("chatText");
		const text = input.value.trim();
		if(!text || !s.connected) return;
		if(/[^\x20-\x7e]/.test(text)){ $("chatNote").textContent = "Uzebox screens show plain ASCII only: letters, digits and punctuation."; return; }
		s.ws.send(JSON.stringify({op:"chat", chan:s.chan, text}));
		input.value = ""; updateCount(); $("chatNote").textContent = "";
	}

	/* ---------- rooms ---------- */
	function requestRooms(){ if(s.connected) s.ws.send(JSON.stringify({op:"rooms"})); }
	function roomNode(room){
		const item = el("li", "room");
		const info = el("div");
		const known = s.titles[room.rom_hex];
		const title = el("div", "title", known || room.rom || "Unknown game");
		const state = el("span", `state ${STATE_CLASS[room.state] || ""}`, STATE_TEXT[room.state] || room.state);
		title.append(state);
		const meta = [`${room.players} of ${room.slots} players`];
		if(room.bots) meta.push(`${room.bots} CPU`);
		if(room.min > 1 && room.min < room.slots) meta.push(`starts with ${room.min}`);
		for(const flag of room.flags || []) if(FLAG_TEXT[flag]) meta.push(FLAG_TEXT[flag]);
		meta.push(room.kind === "relay" ? "UzeNet relay" : "Classic room");
		if(known) meta.push(room.rom);
		info.append(title, el("div", "meta", meta.join(" · ")));
		const seats = el("div", "seats");
		const taken = room.players + (room.bots || 0);
		seats.setAttribute("aria-label", `${taken} of ${room.slots} seats taken`);
		for(let i = 0; i < room.slots; i++) seats.append(el("span", i < taken ? "seat taken" : "seat"));
		item.append(info, seats);
		return item;
	}
	function renderRooms(){
		const list = $("roomList");
		const rooms = [...(s.rooms.classic || []), ...(s.rooms.relay || [])];
		const denied = s.roomsDenied.classic && s.roomsDenied.relay;
		const note = $("roomsNote");
		note.classList.toggle("hidden", !denied);
		if(denied){ note.textContent = "This account cannot see matchmaking rooms."; note.classList.add("error"); }
		const joinable = rooms.filter(room => (STATE_ORDER[room.state] ?? 9) < 3).length;
		showBadge("roomCount", joinable);
		if(!rooms.length){
			if(denied) list.replaceChildren();
			else list.replaceChildren(el("li", "roomEmpty", "No open rooms right now. Start a game online and it will appear here."));
			return;
		}
		const sorted = rooms.sort((a, b) => (STATE_ORDER[a.state] ?? 9) - (STATE_ORDER[b.state] ?? 9) ||
			String(s.titles[a.rom_hex] || a.rom).localeCompare(String(s.titles[b.rom_hex] || b.rom)));
		list.replaceChildren(...sorted.map(roomNode));
	}
	function scheduleRooms(){
		clearInterval(s.roomsTimer);
		s.roomsTimer = setInterval(() => { if(!document.hidden && s.tab === "rooms") requestRooms(); }, ROOM_REFRESH_MS);
	}

	/* ---------- tabs ---------- */
	function showBadge(id, count){
		const badge = $(id);
		badge.textContent = String(count);
		badge.classList.toggle("hidden", !count);
	}
	function selectTab(tab, focus){
		s.tab = tab;
		for(const [name, button, panel] of [["chat", $("tabChat"), $("panelChat")], ["rooms", $("tabRooms"), $("panelRooms")]]){
			const on = name === tab;
			button.setAttribute("aria-selected", String(on));
			button.tabIndex = on ? 0 : -1;
			panel.classList.toggle("hidden", !on);
			if(on && focus) button.focus();
		}
		if(tab === "chat"){ s.unseen = 0; showBadge("chatBadge", 0); $("chatLog").scrollTop = $("chatLog").scrollHeight; }
		else requestRooms();
	}

	/* ---------- connection ---------- */
	function setConnected(on){
		s.connected = on;
		for(const id of ["chatText", "chatSend", "refreshRooms"]) $(id).disabled = !on;
	}
	function scheduleRetry(){
		clearTimeout(s.retryTimer);
		const delay = Math.min(30, 2 ** Math.min(s.retry++, 5)) * 1000;
		setStatus(`Reconnecting in ${delay / 1000} s…`, "bad");
		s.retryTimer = setTimeout(connect, delay);
	}
	function handle(event){
		let data;
		try{ data = JSON.parse(event.data); }catch{ return; }
		if(data.type === "connected"){
			s.uid = data.uid; s.retry = 0;
			setConnected(true);
			setStatus(`Online as ${data.player}`, "ok");
			$("reconnect").classList.add("hidden");
			system(`Joined the lobby as ${data.player}.`);
			requestRooms();
		}else if(data.type === "chat"){
			const chan = Number.isInteger(data.chan) && data.chan >= 0 && data.chan < CHANNELS ? data.chan : 0;
			addLine(chan, {kind:"chat", uid:data.uid, name:String(data.name), text:String(data.text), at:new Date()});
		}else if(data.type === "rooms"){
			const source = data.source === "relay" ? "relay" : "classic";
			s.rooms[source] = Array.isArray(data.rooms) ? data.rooms : [];
			s.roomsDenied[source] = false;
			renderRooms();
		}else if(data.type === "rooms_error"){
			// One list may be denied (relay matches need gameplay permission); show the other.
			for(const source of data.source ? [data.source] : ["classic", "relay"]){
				s.rooms[source] = [];
				s.roomsDenied[source] = data.status === "denied";
			}
			renderRooms();
		}else if(data.type === "error"){
			$("chatNote").textContent = String(data.text);
		}
	}
	async function connect(){
		clearTimeout(s.retryTimer);
		if(s.ws && s.ws.readyState <= 1) return;
		setStatus("Connecting…");
		$("reconnect").classList.add("hidden");
		try{ s.me = await api("/api/me"); }
		catch(error){
			if(error.status === 401){ showSignedOut(); return; }
			scheduleRetry(); return;
		}
		if(!s.me || !s.me.csrf_token){ showSignedOut(); return; }
		const ws = new WebSocket(`${location.protocol === "https:" ? "wss" : "ws"}://${location.host}/browser/ws`);
		s.ws = ws;
		ws.onopen = () => ws.send(JSON.stringify({protocol:"uzespy-v1", csrf:s.me.csrf_token}));
		ws.onmessage = handle;
		ws.onclose = event => {
			if(s.ws !== ws) return;
			const was = s.connected;
			setConnected(false);
			if(was) system("Disconnected from the lobby.");
			if(event.code === 1008){
				// Policy closes (sign-in, permissions, another open tab) will not fix themselves.
				setStatus(event.reason || "Disconnected", "bad");
				$("reconnect").classList.remove("hidden");
				return;
			}
			if(event.reason) $("chatNote").textContent = event.reason;
			scheduleRetry();
		};
	}
	function showSignedOut(){
		setStatus("Signed out", "bad");
		$("lobby").classList.add("hidden");
		$("signedOut").classList.remove("hidden");
	}

	/* ---------- start ---------- */
	$("chatForm").addEventListener("submit", send);
	$("chatText").addEventListener("input", updateCount);
	$("refreshRooms").addEventListener("click", requestRooms);
	$("reconnect").addEventListener("click", () => { s.retry = 0; connect(); });
	$("tabChat").addEventListener("click", () => selectTab("chat"));
	$("tabRooms").addEventListener("click", () => selectTab("rooms"));
	document.querySelector(".spyTabs").addEventListener("keydown", event => {
		if(event.key === "ArrowLeft" || event.key === "ArrowRight") selectTab(s.tab === "chat" ? "rooms" : "chat", true);
	});
	document.addEventListener("visibilitychange", () => { if(!document.hidden && s.tab === "rooms") requestRooms(); });
	api("/api/roms").then(data => {
		for(const rom of data.roms || []) if(rom.room_rom_id_hex) s.titles[String(rom.room_rom_id_hex).toLowerCase()] = rom.title;
		if(s.rooms.classic || s.rooms.relay) renderRooms();
	}).catch(() => { /* Titles are optional; rooms fall back to the 8-letter ROM id. */ });
	$("lobby").classList.remove("hidden");
	renderChannels(); renderLog(); scheduleRooms();
	connect();
})();
