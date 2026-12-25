const byId = id => document.getElementById(id);
let csrfToken = "";
let permissionNames = [];
let users = [];
let operationsSnapshot = null;
let operationsTimer = null;
let lifecycleSnapshot = null;
let lifecycleFetchedAt = 0;
let invites = [];
let eloGames = [];
let highscoreBoards = [];

const permissionLabels = {
	"room.use":"Rooms",
	"radio.use":"UzeNet Radio",
	"chat.use":"Chat",
	"gameplay.use":"Gameplay",
	"matchmaking.use":"Matchmaking",
	"sideload.use":"Sideload / files",
	"updater.use":"ROM updater",
	"lichess.use":"Lichess chess",
	"roms.download":"ROM downloads",
	"scores.submit":"Scores / Elo",
	"phone.use":"Phone",
	"external.proxy":"External proxy",
	"ssh.use":"SSH",
	"browser.use":"Web browser",
	"unos.files":"UNOS H:/ Drive",
	"unos.agent":"UNOS AI Agent",
	"unos.vnc":"UNOS VNC Client",
	"developer.upload":"Developer upload",
	"admin.access":"Administration"
};

async function api(path, options={}){
	const response = await fetch(path, {credentials:"include", cache:"no-store", ...options});
	const result = await response.json().catch(() => ({}));
	if(!response.ok) throw Object.assign(new Error(result.error || `HTTP ${response.status}`), {status:response.status});
	return result;
}

function formatTime(value){
	return value ? new Date(value * 1000).toLocaleString() : "Never";
}

function roleLabel(user){
	if(user.role === "founder") return "Founder";
	if(user.role === "admin") return "Admin";
	return "User";
}

function userName(uid){
	if(Number(uid) === 65535) return "Guest";
	const user = users.find(item => Number(item.id) === Number(uid));
	return user ? user.display_name : `User #${uid}`;
}

function formatDurationMs(value){
	const ms = Math.max(0, Number(value) || 0);
	if(ms < 1000) return `${Math.round(ms)} ms`;
	const seconds = ms / 1000;
	if(seconds < 60) return `${seconds.toFixed(seconds < 10 ? 1 : 0)} s`;
	const minutes = seconds / 60;
	if(minutes < 60) return `${minutes.toFixed(minutes < 10 ? 1 : 0)} min`;
	return `${(minutes / 60).toFixed(1)} h`;
}

function setServiceState(id, service){
	const node = byId(id);
	node.className = "opsState";
	if(!service || !service.available){ node.textContent = "Unavailable"; node.classList.add("opsDown"); return; }
	if(service.stale){ node.textContent = `Stale · ${service.age_seconds ?? "?"}s`; node.classList.add("opsWarn"); return; }
	node.textContent = "Live";
	node.classList.add("opsLive");
}

function metric(label, value, detail=""){
	const card = document.createElement("div"); card.className = "metricCard";
	const number = document.createElement("strong"); number.textContent = String(value);
	const name = document.createElement("span"); name.textContent = label;
	card.append(number, name);
	if(detail){ const hint=document.createElement("small"); hint.textContent=detail; card.appendChild(hint); }
	return card;
}

function emptyRow(tbody, text, columns){
	const row=document.createElement("tr"); const cell=document.createElement("td"); cell.colSpan=columns; cell.className="hint"; cell.textContent=text; row.appendChild(cell); tbody.appendChild(row);
}

function compactBytes(value){
	const bytes=Number(value)||0;
	if(bytes < 1024) return `${bytes} B`;
	if(bytes < 1024*1024) return `${(bytes/1024).toFixed(1)} KiB`;
	return `${(bytes/(1024*1024)).toFixed(1)} MiB`;
}

function buildStatus(build){
	if(!build) return "—";
	const local=Number(build.client_build)||0;
	const official=build.catalog_build === null || build.catalog_build === undefined ? null : Number(build.catalog_build);
	const result=build.catalog_result || build.result || "";
	if(result === "current") return `${local} / ${official ?? local} · Current`;
	if(result === "update") return `${local} / ${official ?? "—"} · UPDATE`;
	if(result === "local_newer") return `${local} / ${official ?? "—"} · DEV`;
	if(result === "missing") return `${local} / — · Missing`;
	return `${local} / ${official ?? "—"}`;
}

const tunnelNames=["Chat","Radio","Gameplay","Matchmaking","Sideload","Updater","Lichess","Scores/Elo"];

function renderRoom(room){
	setServiceState("roomState", room);
	const metrics=byId("roomMetrics"); metrics.replaceChildren();
	const summary = room && room.summary || {};
	const counters = room && room.counters || {};
	metrics.append(
		metric("Clients", summary.clients || 0, `${summary.certificate_clients || 0} certificate`),
		metric("Matches", (summary.open_matches || 0) + (summary.running_matches || 0), `${summary.running_matches || 0} running`),
		metric("Sidecars", summary.sidecars || 0),
		metric("Logins", counters.login_ok || 0, `${counters.login_failed || 0} failed`)
	);
	const body=byId("roomClients"); body.replaceChildren();
	const clients = room && room.available && Array.isArray(room.clients) ? room.clients : [];
	for(const client of clients){
		const row=document.createElement("tr");
		const auth = client.certificate ? "Certificate" : client.tls ? "Legacy / TLS" : "Plain";
		const transport = client.tcp_gameplay ? `TCP${client.tcp_ready ? " ready" : ""}` : client.udp_ready ? "UDP ready" : "TCP";
		const rsvp = client.rsvp_id ? `#${client.rsvp_id} slot ${Number(client.slot)+1}` : "—";
		const build = buildStatus(client.rom_build);
		for(const value of [userName(client.uid), client.rom_id || "—", build, auth, transport, rsvp, client.ip || "—", formatDurationMs(client.idle_ms)]){
			const cell=document.createElement("td"); cell.textContent=value; row.appendChild(cell);
		}
		body.appendChild(row);
	}
	if(!clients.length) emptyRow(body, room && room.available ? "No connected clients." : "Room snapshot unavailable.", 8);

	const matchesBody=byId("roomMatches"); matchesBody.replaceChildren();
	const matches = room && room.available && Array.isArray(room.matches) ? room.matches : [];
	for(const match of matches){
		const row=document.createElement("tr");
		for(const value of [`#${match.id}`, match.rom_id || "—", match.state || "—", `${match.players || 0}/${match.slots || 0} (min ${match.min_players || 0})`, match.state === "running" ? String(match.frame || 0) : "—"]){
			const cell=document.createElement("td"); cell.textContent=value; row.appendChild(cell);
		}
		matchesBody.appendChild(row);
	}
	if(!matches.length) emptyRow(matchesBody, room && room.available ? "No active RSVPs or matches." : "Room snapshot unavailable.", 5);

	const tunnelsBody=byId("roomTunnels"); tunnelsBody.replaceChildren();
	const tunnels=room && room.available && Array.isArray(room.tunnels) ? room.tunnels : [];
	for(const tunnel of tunnels){
		const row=document.createElement("tr");
		const name=tunnelNames[Number(tunnel.id)] || `Tunnel ${tunnel.id}`;
		const inbound=`${tunnel.client_frames || 0} · ${compactBytes(tunnel.client_bytes)}`;
		const outbound=`${tunnel.service_frames || 0} · ${compactBytes(tunnel.service_bytes)}`;
		for(const value of [name, inbound, outbound, String(tunnel.denied || 0)]){ const cell=document.createElement("td"); cell.textContent=value; row.appendChild(cell); }
		tunnelsBody.appendChild(row);
	}
	if(!tunnels.length) emptyRow(tunnelsBody, room && room.available ? "No tunnel traffic since Room started." : "Room snapshot unavailable.", 4);
}

function qualityPolicy(value){
	const names=["Balanced","Reliable","Quality","Fixed 1","Fixed 2","Fixed 3","Fixed 4"];
	return names[Number(value)] || `Policy ${value}`;
}

function renderRadio(radio, roms){
	setServiceState("radioState", radio);
	const metrics=byId("radioMetrics"); metrics.replaceChildren();
	const sessions = radio && radio.available && Array.isArray(radio.sessions) ? radio.sessions : [];
	const streaming = sessions.filter(item => Number(item.stream_workers) > 0).length;
	const health = radio && radio.station_health || {};
	metrics.append(
		metric("Sessions", sessions.length, `${streaming} streaming`),
		metric("Workers", radio && radio.stream_workers || 0, `${radio && radio.search_workers || 0} search`),
		metric("Room link", radio && radio.room_connected ? "Up" : "Down"),
		metric("Updater", roms && roms.available && !roms.stale && roms.room_connected ? "Up" : "Down", roms && roms.available ? `${roms.checks_total || 0} checks` : "snapshot unavailable"),
		metric("Curated", health.available ? `${health.healthy}/${health.total}` : "—", health.available ? `${health.unhealthy} unhealthy${health.stale ? " · stale" : ""}` : "health unavailable")
	);
	const body=byId("radioSessions"); body.replaceChildren();
	for(const session of sessions){
		const row=document.createElement("tr");
		const capacity=Number(session.buffer_capacity)||0, fill=Number(session.buffer_samples)||0;
		const percent=capacity ? Math.round(fill*100/capacity) : null;
		const buffer=percent === null ? "—" : `${percent}% · U${session.underruns || 0}/D${session.drops || 0}`;
		const audio=Number(session.audio_age_ms) === 65535 ? "—" : formatDurationMs(session.audio_age_ms);
		const state=Number(session.stream_workers)>0 ? (session.paused ? "Paused" : "Streaming") : Number(session.search_workers)>0 ? "Searching" : session.protocol_ready ? "Idle" : "Negotiating";
		const station=session.station || "—";
		const quality=`${session.quality_bits || 1}-bit ${qualityPolicy(session.quality_policy)}`;
		const build=buildStatus(session.rom_build);
		for(const value of [userName(session.uid), station, build, quality, buffer, audio, state]){
			const cell=document.createElement("td"); cell.textContent=value; if(value===station && session.metadata){ cell.title=session.metadata; } row.appendChild(cell);
		}
		const actionCell=document.createElement("td");
		const restart=document.createElement("button"); restart.type="button"; restart.className="btn opsAction"; restart.textContent="Restart";
		restart.disabled=Number(session.stream_workers) <= 0;
		restart.addEventListener("click", async () => {
			if(!confirm(`Restart the active Radio source for ${userName(session.uid)}?`)) return;
			restart.disabled=true;
			try{
				await api("/api/admin/radio/restart", {method:"POST", headers:{"Content-Type":"application/json","X-CSRF-Token":csrfToken}, body:JSON.stringify({uid:Number(session.uid)})});
				byId("opsMsg").textContent=`Restarted Radio source for ${userName(session.uid)}.`;
				await refreshOperations(false);
			}catch(error){ byId("opsMsg").textContent=error.message; restart.disabled=false; }
		});
		actionCell.appendChild(restart); row.appendChild(actionCell);
		body.appendChild(row);
	}
	if(!sessions.length) emptyRow(body, radio && radio.available ? "No active Radio sessions." : "Radio snapshot unavailable.", 8);
}

function lifecycleStateText(state){
	if(state === "healthy") return "Healthy";
	if(state === "warning") return "Attention";
	if(state === "degraded") return "Degraded";
	if(state === "critical") return "Critical";
	return "Unavailable";
}

function renderLifecycle(){
	const snap=lifecycleSnapshot || {};
	const current=snap.current || {};
	const certs=snap.client_certificates || {};
	const state=byId("lifecycleState");
	state.className="opsState";
	state.textContent=lifecycleStateText(snap.state);
	if(snap.state === "healthy") state.classList.add("opsLive");
	else if(snap.state === "warning" || snap.state === "degraded") state.classList.add("opsWarn");
	else state.classList.add("opsDown");
	const metrics=byId("lifecycleMetrics"); metrics.replaceChildren();
	metrics.append(
		metric("Root phase", snap.phase || "—", snap.phase === "overlap" ? "34569 bridge required" : snap.phase === "rollback_window" ? "previous root retained" : "34568 primary"),
		metric("TLS leaf", current.server_days_remaining === undefined ? "—" : `${current.server_days_remaining}d`, current.can_renew_leaf ? "auto-renew capable" : "CA key unavailable"),
		metric("Root CA", current.ca_days_remaining === undefined ? "—" : `${current.ca_days_remaining}d`, current.ca_key_present ? "private key present" : "PRIVATE KEY MISSING"),
		metric("Client certs", certs.total || 0, `${certs.renew_now || 0} renew · ${certs.expired || 0} expired`)
	);
	const warnings=Array.isArray(snap.warnings) ? snap.warnings : [];
	byId("lifecycleWarnings").textContent=warnings.join(" ");
	const nextExpiry=certs.next_expiry_at ? formatTime(certs.next_expiry_at) : "None recorded";
	byId("lifecycleDetail").textContent=`Enrollment host ${current.domain || "—"} · next active client certificate expiry: ${nextExpiry} · renewal policy: ${certs.renew_before_days || 180} days.`;
}

async function refreshLifecycle(force=false){
	const now=Date.now();
	if(!force && lifecycleSnapshot && now-lifecycleFetchedAt < 60000) return;
	try{
		lifecycleSnapshot=await api("/api/admin/lifecycle");
		lifecycleFetchedAt=now;
		renderLifecycle();
	}catch(error){
		const state=byId("lifecycleState"); state.textContent="Unavailable"; state.className="opsState opsDown";
		byId("lifecycleWarnings").textContent=error.message;
	}
}

function renderOperations(){
	const snapshot=operationsSnapshot || {};
	renderRoom(snapshot.room || null);
	renderRadio(snapshot.radio || null, snapshot.roms || null);
}

async function refreshOperations(showError=true){
	try{
		operationsSnapshot=await api("/api/admin/operations");
		byId("opsMsg").textContent="";
		renderOperations();
		await refreshLifecycle(false);
	}catch(error){
		if(showError) byId("opsMsg").textContent=error.message;
	}
}

function scheduleOperationsRefresh(){
	if(operationsTimer) clearInterval(operationsTimer);
	operationsTimer=setInterval(() => { if(!document.hidden) refreshOperations(false); }, 5000);
}

function inviteStateTime(invite){
	if(invite.state === "active") return invite.activated_at ? `Activated ${formatTime(invite.activated_at)}` : "Activated";
	if(invite.state === "revoked") return invite.revoked_at ? `Revoked ${formatTime(invite.revoked_at)}` : "Revoked";
	if(invite.state === "expired") return `Expired ${formatTime(invite.expires_at)}`;
	if(invite.state === "enrolling") return `Started ${formatTime(invite.started_at)} · expires ${formatTime(invite.expires_at)}`;
	return `Expires ${formatTime(invite.expires_at)}`;
}

function renderInvites(){
	const list=byId("inviteList");
	const showTerminal=byId("showTerminalInvites").checked;
	list.replaceChildren();
	const visible=invites.filter(invite => showTerminal || ["new","enrolling"].includes(invite.state));
	for(const invite of visible){
		const row=document.createElement("section"); row.className="adminInvite";
		const main=document.createElement("div"); main.className="adminInviteMain";
		const title=document.createElement("div");
		const name=document.createElement("strong"); name.textContent=invite.display_name;
		const state=document.createElement("span"); state.className=`inviteState inviteState-${invite.state}`; state.textContent=invite.state;
		title.append(name,state);
		const meta=document.createElement("div"); meta.className="hint";
		const purpose=invite.replaces_device_code_id ? "REPLACE" : (invite.purpose === "device" ? "DEVICE" : "ACCOUNT");
		const account=invite.account_name ? ` · Account ${invite.account_name}` : "";
		const device=invite.device_code_id ? ` · Device #${invite.device_code_id}` : "";
		meta.textContent=`#${invite.id} · ${purpose} · ${inviteStateTime(invite)}${account}${device}`;
		main.append(title,meta);
		if(invite.note){ const note=document.createElement("div"); note.className="hint"; note.textContent=invite.note; main.appendChild(note); }
		row.appendChild(main);
		if(["new","enrolling"].includes(invite.state)){
			const revoke=document.createElement("button"); revoke.className="btn danger"; revoke.type="button"; revoke.textContent="Revoke";
			revoke.addEventListener("click", async()=>{
				const warning=invite.state === "enrolling" ? (invite.replaces_device_code_id ? " The old device will remain valid; the unproven replacement will be discarded." : (invite.purpose === "device" ? " The unproven device will be discarded; the active account is unchanged." : " This will suspend the pending account and prevent certificate activation.")) : "";
				if(!confirm(`Revoke the invitation for ${invite.display_name}?${warning}`)) return;
				revoke.disabled=true; byId("inviteMsg").textContent="";
				try{
					await api(`/api/admin/invites/${invite.id}`, {method:"DELETE",headers:{"X-CSRF-Token":csrfToken}});
					invite.state="revoked"; invite.revoked_at=Math.floor(Date.now()/1000);
					byId("inviteMsg").textContent=`Invitation for ${invite.display_name} revoked.`; renderInvites();
				}catch(error){ byId("inviteMsg").textContent=error.message; revoke.disabled=false; }
			});
			row.appendChild(revoke);
		}
		list.appendChild(row);
	}
	if(!visible.length){ const empty=document.createElement("p"); empty.className="small"; empty.textContent=showTerminal ? "No invitations have been issued." : "No pending invitations."; list.appendChild(empty); }
}

function revealInvite(result){
	invites.unshift(result.invite);
	byId("inviteSecretCode").textContent=result.invite_code;
	byId("inviteSecretBox").classList.remove("hidden");
	const kind=result.invite.replaces_device_code_id ? "Replacement invitation" : (result.invite.purpose === "device" ? "Device invitation" : "Account invitation");
	byId("inviteMsg").textContent=`${kind} created for ${result.invite.display_name}. Send the displayed code by private message.` + (result.invite.purpose === "account" ? " The recipient must first review and accept the agreement at https://uzenet.us/console-agreement.html, then enter the invitation on the console." : "");
	renderInvites();
	byId("inviteSecretBox").scrollIntoView({behavior:"smooth",block:"center"});
}

function renderUsers(){
	const list = byId("userList");
	const needle = byId("userSearch").value.trim().toLocaleLowerCase();
	const roleFilter = byId("roleFilter").value;
	const statusFilter = byId("statusFilter").value;
	list.replaceChildren();
	for(const user of users){
		if(needle && !user.display_name.toLocaleLowerCase().includes(needle)) continue;
		if(roleFilter && user.role !== roleFilter) continue;
		if(statusFilter && user.status !== statusFilter) continue;
		const card = document.createElement("section");
		card.className = "adminUser";

		const header = document.createElement("div");
		header.className = "adminUserHeader";
		const identity = document.createElement("div");
		const name = document.createElement("strong");
		name.textContent = user.display_name;
		const meta = document.createElement("div");
		meta.className = "hint";
		const lastLogin = user.last_login_at ? formatTime(user.last_login_at) : "Never";
		const lastDevice = user.last_device_at ? formatTime(user.last_device_at) : "Never";
		meta.textContent = `#${user.id} · ${user.status} · Devices ${user.active_devices || 0} (${user.ssl_devices || 0} SSL) · Web login ${lastLogin} · Device ${lastDevice}`;
		identity.append(name, meta);
		const role = document.createElement("span");
		role.className = `roleBadge role-${user.role}`;
		role.textContent = roleLabel(user);
		header.append(identity, role);

		const grid = document.createElement("div");
		grid.className = "adminPermissionGrid";
		const granted = new Set(user.permissions || []);
		for(const permission of permissionNames){
			const label = document.createElement("label");
			label.className = "permissionToggle";
			const input = document.createElement("input");
			input.type = "checkbox";
			input.checked = user.is_founder || granted.has(permission);
			input.disabled = Boolean(user.is_founder);
			const text = document.createElement("span");
			text.textContent = permissionLabels[permission] || permission;
			label.append(input, text);
			if(!user.is_founder){
				input.addEventListener("change", async () => {
					const enabled = input.checked;
					input.disabled = true;
					byId("adminMsg").textContent = "";
					try{
						const result = await api(`/api/admin/users/${user.id}/permissions`, {
							method:"POST",
							headers:{"content-type":"application/json", "X-CSRF-Token":csrfToken},
							body:JSON.stringify({permission, enabled})
						});
						Object.assign(user, result.user);
						byId("adminMsg").textContent = `${permissionLabels[permission] || permission} ${enabled ? "enabled" : "disabled"} for ${user.display_name}.`;
						renderUsers();
					}catch(error){
						input.checked = !enabled;
						input.disabled = false;
						byId("adminMsg").textContent = error.message;
					}
				});
			}
			grid.appendChild(label);
		}
		const userActions=document.createElement("div"); userActions.className="adminUserActions";
		if(user.status === "active"){
			const deviceInvite=document.createElement("button"); deviceInvite.type="button"; deviceInvite.className="btn"; deviceInvite.textContent="Invite another device";
			deviceInvite.addEventListener("click", async()=>{
				if(!confirm(`Create a 7-day UNTool (Uzenet Tool) invitation for an additional device on ${user.display_name}?`)) return;
				deviceInvite.disabled=true; byId("inviteMsg").textContent=""; byId("inviteSecretBox").classList.add("hidden");
				try{ revealInvite(await api("/api/admin/invites", {method:"POST",headers:{"content-type":"application/json","X-CSRF-Token":csrfToken},body:JSON.stringify({user_id:user.id,days:7,note:"Additional device"})})); }
				catch(error){ byId("inviteMsg").textContent=error.message; }
				finally{ deviceInvite.disabled=false; }
			});
			userActions.appendChild(deviceInvite);
	
			for(const device of (user.devices || [])){
				if(!device.ssl_associated || (device.invite_state && device.invite_state !== "active")) continue;
				const wrap=document.createElement("span"); wrap.className="adminDeviceReplace";
				const replace=document.createElement("button"); replace.type="button"; replace.className="btn";
				const renewalDue = device.renewal_state === "renew_now" || device.renewal_state === "expired";
				replace.textContent=device.replacement_pending ? `Replacement pending: ${device.label}` : (renewalDue ? `Renew / recover ${device.label}` : `Replace / renew / recover ${device.label}`);
				replace.disabled=Boolean(device.replacement_pending);
				if(device.not_after_at) replace.title=`Certificate expires ${formatTime(device.not_after_at)}${renewalDue ? " — renewal recommended" : ""}`;
				replace.addEventListener("click", async()=>{
					if(!confirm(`Create a 7-day replacement/renewal/recovery invitation for ${user.display_name}'s ${device.label}? The existing certificate stays valid until the new one proves possession.`)) return;
					replace.disabled=true; byId("inviteMsg").textContent=""; byId("inviteSecretBox").classList.add("hidden");
					try{
						const result=await api("/api/admin/invites", {method:"POST",headers:{"content-type":"application/json","X-CSRF-Token":csrfToken},body:JSON.stringify({user_id:user.id,replace_device_id:device.id,days:7,note:`Replace/renew device #${device.id}`})});
						device.replacement_pending=true; revealInvite(result); renderUsers();
					}catch(error){ byId("inviteMsg").textContent=error.message; replace.disabled=false; }
				});
				wrap.appendChild(replace); userActions.appendChild(wrap);
			}
		}
		if(user.is_founder){
			const note = document.createElement("p");
			note.className = "hint founderNote";
			note.textContent = "Founder privileges are permanent and always enabled.";
			card.append(header, grid, note, userActions);
		}else{
			card.append(header, grid, userActions);
		}
		list.appendChild(card);
	}
	if(!list.children.length){
		const empty = document.createElement("p");
		empty.className = "small";
		empty.textContent = "No users match that search.";
		list.appendChild(empty);
	}
}

function renderEloGames(){
	const list=byId("eloGameList");
	list.replaceChildren();
	if(!eloGames.length){ const p=document.createElement("p"); p.className="small"; p.textContent="No games have Elo configuration or rated matches yet."; list.appendChild(p); return; }
	for(const game of eloGames){
		const card=document.createElement("section"); card.className="adminRom";
		const header=document.createElement("div"); header.className="adminOpsHeading";
		const info=document.createElement("div");
		const title=document.createElement("h3"); title.textContent=game.name || game.room_rom_id;
		const meta=document.createElement("div"); meta.className="hint";
		meta.textContent=`${game.room_rom_id} · ${game.enabled ? "Rated" : "Disabled"} · Start ${game.initial_rating} · K=${game.k_factor} · ${game.players || 0} players`;
		info.append(title,meta);
		const actions=document.createElement("div"); actions.className="actions";
		const edit=document.createElement("button"); edit.className="btn"; edit.type="button"; edit.textContent="Edit";
		edit.addEventListener("click",()=>{ byId("eloRomId").value=game.room_rom_id; byId("eloInitial").value=String(game.initial_rating); byId("eloK").value=String(game.k_factor); byId("eloEnabled").value=game.enabled ? "1" : "0"; byId("eloRomId").focus(); });
		const history=document.createElement("button"); history.className="btn"; history.type="button"; history.textContent="History";
		const historyBox=document.createElement("div"); historyBox.className="hint hidden";
		history.addEventListener("click",async()=>{
			if(!historyBox.classList.contains("hidden")){ historyBox.classList.add("hidden"); return; }
			history.disabled=true;
			try{
				const data=await api(`/api/admin/elo-history/${encodeURIComponent(game.room_rom_id)}`);
				const matches=(data.matches||[]).slice(0,10);
				historyBox.textContent=matches.length ? matches.map(m=>{
					const result=Number(m.player1_result)===2?"beat":Number(m.player1_result)===0?"lost to":"drew";
					const d1=Number(m.player1_delta); const d2=Number(m.player2_delta);
					return `${formatTime(m.created_at)} · ${m.player1_name} ${result} ${m.player2_name} · ${m.player1_before}→${m.player1_after} (${d1>=0?"+":""}${d1}) / ${m.player2_before}→${m.player2_after} (${d2>=0?"+":""}${d2})`;
				}).join("\n") : "No rated matches yet.";
				historyBox.style.whiteSpace="pre-line"; historyBox.classList.remove("hidden");
			}catch(error){ historyBox.textContent=error.message; historyBox.classList.remove("hidden"); }
			finally{ history.disabled=false; }
		});
		actions.append(edit,history); header.append(info,actions); card.append(header,historyBox);
		if((game.top || []).length){
			const standings=document.createElement("div"); standings.className="hint";
			standings.textContent=(game.top || []).slice(0,5).map((row,index)=>`${index+1}. ${row.name} ${row.rating} (${row.games} games)`).join(" · ");
			card.appendChild(standings);
		}
		list.appendChild(card);
	}
}

function renderHighscoreBoards(){
	const list=byId("highscoreBoardList"); list.replaceChildren();
	if(!highscoreBoards.length){ const p=document.createElement("p"); p.className="small"; p.textContent="No high-score boards yet."; list.appendChild(p); return; }
	for(const board of highscoreBoards){
		const card=document.createElement("section"); card.className="adminRom";
		const header=document.createElement("div"); header.className="adminOpsHeading";
		const info=document.createElement("div"); const title=document.createElement("h3"); title.textContent=`${board.game_name} — ${board.name}`;
		const meta=document.createElement("div"); meta.className="hint"; meta.textContent=`${board.room_rom_id} · Board ${board.board_id} · ${board.enabled?"Enabled":"Disabled"} · ${board.sort_order==="low"?"Lower":"Higher"} is better · ${board.players||0} players · ${board.submissions||0} submissions`;
		info.append(title,meta);
		const actions=document.createElement("div"); actions.className="actions";
		const edit=document.createElement("button"); edit.className="btn"; edit.type="button"; edit.textContent="Edit";
		edit.addEventListener("click",()=>{ byId("scoreRomId").value=board.room_rom_id; byId("scoreBoardId").value=String(board.board_id); byId("scoreBoardName").value=board.name; byId("scoreSort").value=board.sort_order; byId("scoreUnit").value=board.unit||""; byId("scoreEnabled").value=board.enabled?"1":"0"; byId("scoreRomId").focus(); });
		const history=document.createElement("button"); history.className="btn"; history.type="button"; history.textContent="Submissions";
		const historyBox=document.createElement("div"); historyBox.className="hint hidden";
		history.addEventListener("click",async()=>{ if(!historyBox.classList.contains("hidden")){historyBox.classList.add("hidden"); return;} history.disabled=true; try{ const data=await api(`/api/admin/highscore-history/${encodeURIComponent(board.room_rom_id)}/${board.board_id}`); const rows=(data.entries||[]).slice(0,15); historyBox.textContent=rows.length?rows.map(r=>`${formatTime(r.created_at)} · ${r.name}: ${r.score}${board.unit?` ${board.unit}`:""}`).join("\n"):"No submissions yet."; historyBox.style.whiteSpace="pre-line"; historyBox.classList.remove("hidden"); }catch(error){historyBox.textContent=error.message; historyBox.classList.remove("hidden");}finally{history.disabled=false;} });
		actions.append(edit,history); header.append(info,actions); card.append(header,historyBox);
		if((board.top||[]).length){ const top=document.createElement("div"); top.className="hint"; top.textContent=(board.top||[]).slice(0,5).map(r=>`#${r.rank} ${r.name} ${r.score}${board.unit?` ${board.unit}`:""}`).join(" · "); card.appendChild(top); }
		list.appendChild(card);
	}
}

let guestGrantablePerms = [];
let guestPasses = [];

function renderPermCheckboxGrid(container, permList, selectedSet){
	container.innerHTML = "";
	for(const perm of permList){
		const label = document.createElement("label");
		label.style.display = "flex";
		label.style.alignItems = "center";
		label.style.gap = "6px";
		label.style.fontSize = "13px";
		const cb = document.createElement("input");
		cb.type = "checkbox";
		cb.value = perm;
		cb.checked = selectedSet.has(perm);
		const txt = document.createElement("span");
		txt.textContent = PERMISSION_LABELS[perm] || perm;
		label.append(cb, txt);
		container.appendChild(label);
	}
}

function checkedPermsIn(container){
	return Array.from(container.querySelectorAll("input[type=checkbox]:checked")).map(el => el.value);
}

function renderGuestPasses(){
	const box = byId("gpList");
	if(!box) return;
	box.innerHTML = "";
	if(!guestPasses.length){
		const p = document.createElement("p");
		p.className = "hint";
		p.textContent = "No guest passes created yet.";
		box.appendChild(p);
		return;
	}
	for(const gp of guestPasses){
		const card = document.createElement("div");
		card.className = "adminRomCard";
		card.style.padding = "12px 14px";
		const hdr = document.createElement("div");
		hdr.style.display = "flex";
		hdr.style.justifyContent = "space-between";
		hdr.style.alignItems = "center";
		hdr.style.flexWrap = "wrap";
		hdr.style.gap = "8px";
		const title = document.createElement("div");
		const stTxt = gp.revoked_at ? "REVOKED" : (gp.active ? "ACTIVE" : "EXPIRED");
		const expTxt = gp.expires_at ? ("Expires " + formatTime(gp.expires_at)) : "No expiry";
		const usedTxt = gp.last_used_at ? ("Last used " + formatTime(gp.last_used_at)) : "Never used";
		title.innerHTML = `<strong>${gp.label}</strong> <code style="margin-left:6px;">…${gp.code_hint}</code> <span class="hint" style="margin-left:8px;">[${stTxt}] · ${expTxt} · ${usedTxt}${gp.note ? " · " + gp.note.replace(/[<>&]/g,"") : ""}</span>`;
		const acts = document.createElement("div");
		acts.style.display = "flex";
		acts.style.gap = "6px";
		if(!gp.revoked_at){
			const rev = document.createElement("button");
			rev.type = "button"; rev.className = "btn"; rev.textContent = "Revoke";
			rev.addEventListener("click", async () => {
				if(!confirm(`Revoke guest pass for ${gp.label}?`)) return;
				rev.disabled = true;
				try{
					const res = await api(`/api/admin/guest-passes/${gp.id}/revoke`, {method:"POST", headers:{"X-CSRF-Token":csrfToken}});
					const idx = guestPasses.findIndex(x => x.id === gp.id);
					if(idx >= 0) guestPasses[idx] = res.pass;
					renderGuestPasses();
					byId("gpMsg").textContent = `Revoked guest pass for ${gp.label}.`;
				}catch(e){ byId("gpMsg").textContent = e.message; rev.disabled = false; }
			});
			acts.appendChild(rev);
		}
		const del = document.createElement("button");
		del.type = "button"; del.className = "btn"; del.textContent = "Delete";
		del.addEventListener("click", async () => {
			if(!confirm(`Delete guest pass for ${gp.label}?`)) return;
			del.disabled = true;
			try{
				await api(`/api/admin/guest-passes/${gp.id}`, {method:"DELETE", headers:{"X-CSRF-Token":csrfToken}});
				guestPasses = guestPasses.filter(x => x.id !== gp.id);
				renderGuestPasses();
				byId("gpMsg").textContent = `Deleted guest pass for ${gp.label}.`;
			}catch(e){ byId("gpMsg").textContent = e.message; del.disabled = false; }
		});
		acts.appendChild(del);
		hdr.append(title, acts);
		card.appendChild(hdr);

		const grid = document.createElement("div");
		grid.style.display = "grid";
		grid.style.gridTemplateColumns = "repeat(auto-fill,minmax(165px,1fr))";
		grid.style.gap = "4px 12px";
		grid.style.marginTop = "8px";
		const pset = new Set(gp.permissions || []);
		for(const perm of guestGrantablePerms){
			const lb = document.createElement("label");
			lb.style.display = "flex"; lb.style.alignItems = "center"; lb.style.gap = "6px"; lb.style.fontSize = "12px";
			const cb = document.createElement("input");
			cb.type = "checkbox"; cb.value = perm; cb.checked = pset.has(perm);
			cb.disabled = Boolean(gp.revoked_at);
			cb.addEventListener("change", async () => {
				const next = Array.from(grid.querySelectorAll("input[type=checkbox]:checked")).map(x => x.value);
				cb.disabled = true;
				try{
					const res = await api(`/api/admin/guest-passes/${gp.id}`, {
						method:"PUT",
						headers:{"content-type":"application/json", "X-CSRF-Token":csrfToken},
						body:JSON.stringify({permissions: next})
					});
					const idx = guestPasses.findIndex(x => x.id === gp.id);
					if(idx >= 0) guestPasses[idx] = res.pass;
					byId("gpMsg").textContent = `Updated permissions for ${gp.label}.`;
				}catch(e){
					cb.checked = !cb.checked;
					byId("gpMsg").textContent = e.message;
				}finally{ cb.disabled = false; }
			});
			const sp = document.createElement("span"); sp.textContent = PERMISSION_LABELS[perm] || perm;
			lb.append(cb, sp);
			grid.appendChild(lb);
		}
		card.appendChild(grid);
		box.appendChild(card);
	}
}

if(byId("guestPermsAll")) byId("guestPermsAll").addEventListener("click", () => {
	byId("guestPermChecks").querySelectorAll("input[type=checkbox]").forEach(c => c.checked = true);
});
if(byId("guestPermsNone")) byId("guestPermsNone").addEventListener("click", () => {
	byId("guestPermChecks").querySelectorAll("input[type=checkbox]").forEach(c => c.checked = false);
});
if(byId("gpPermsAll")) byId("gpPermsAll").addEventListener("click", () => {
	byId("gpPermChecks").querySelectorAll("input[type=checkbox]").forEach(c => c.checked = true);
});
if(byId("gpPermsNone")) byId("gpPermsNone").addEventListener("click", () => {
	byId("gpPermChecks").querySelectorAll("input[type=checkbox]").forEach(c => c.checked = false);
});
if(byId("gpCopyCode")) byId("gpCopyCode").addEventListener("click", () => {
	navigator.clipboard?.writeText(byId("gpCreatedCode").textContent || "");
	byId("gpMsg").textContent = "Pass code copied to clipboard.";
});
if(byId("gpCopyLink")) byId("gpCopyLink").addEventListener("click", () => {
	navigator.clipboard?.writeText(byId("gpCreatedLink").textContent || "");
	byId("gpMsg").textContent = "Browser activation link copied to clipboard.";
});
if(byId("guestPassCreateForm")) byId("guestPassCreateForm").addEventListener("submit", async event => {
	event.preventDefault();
	const btn = event.currentTarget.querySelector("button[type=submit]");
	btn.disabled = true; byId("gpMsg").textContent = "";
	try{
		const res = await api("/api/admin/guest-passes", {
			method:"POST",
			headers:{"content-type":"application/json", "X-CSRF-Token":csrfToken},
			body:JSON.stringify({
				label: byId("gpLabel").value.trim(),
				expires_days: Number(byId("gpExpires").value),
				note: byId("gpNote").value.trim(),
				permissions: checkedPermsIn(byId("gpPermChecks")),
			}),
		});
		guestPasses.unshift(res.pass);
		renderGuestPasses();
		const fullLink = location.origin + (res.activate_path || res.activate_api_path);
		byId("gpCreatedCode").textContent = res.code;
		byId("gpCreatedLink").textContent = fullLink;
		byId("gpCreatedBox").classList.remove("hidden");
		byId("gpLabel").value = "";
		byId("gpNote").value = "";
		byId("gpMsg").textContent = `Created Guest Pass for ${res.pass.label}.`;
	}catch(error){ byId("gpMsg").textContent = error.message; }
	finally{ btn.disabled = false; }
});

byId("downloadPolicyForm").addEventListener("submit", async event => {
    event.preventDefault();
    const button = event.currentTarget.querySelector("button[type=submit]"); button.disabled = true;
    try{
        const guestPerms = byId("guestPermChecks") ? checkedPermsIn(byId("guestPermChecks")) : [];
        const settings = await api("/api/admin/settings", {method:"PUT", headers:{"content-type":"application/json", "X-CSRF-Token":csrfToken}, body:JSON.stringify({public_rom_downloads:byId("publicRomDownloads").checked, browser_guests:byId("browserGuests").checked, browser_guests_registered:byId("browserGuestsRegistered").checked, browser_guest_hourly_limit:Number(byId("browserGuestHourlyLimit").value), guest_permissions:guestPerms})});
        byId("publicRomDownloads").checked = settings.public_rom_downloads;
        byId("browserGuests").checked = settings.browser_guests;
        byId("browserGuestsRegistered").checked = settings.browser_guests_registered;
        byId("browserGuestHourlyLimit").value = settings.browser_guest_hourly_limit;
        if(byId("guestPermChecks")) renderPermCheckboxGrid(byId("guestPermChecks"), settings.guest_grantable_permissions || guestGrantablePerms, new Set(settings.guest_permissions || []));
        byId("downloadPolicyMsg").textContent = "Download and guest-play settings saved.";
    }catch(error){ byId("downloadPolicyMsg").textContent = error.message; }
    finally{ button.disabled = false; }
});

async function initialize(){
	try{
		const me = await api("/api/me");
		if(!me.is_admin) throw Object.assign(new Error("Administrator access required."), {status:403});
		csrfToken = me.csrf_token;
		const [data, romData, opsData, inviteData, lifecycleData, eloData, highscoreData, phoneData] = await Promise.all([api("/api/admin/users"), api("/api/admin/roms"), api("/api/admin/operations"), api("/api/admin/invites"), api("/api/admin/lifecycle"), api("/api/admin/elo"), api("/api/admin/highscores"), api("/api/admin/phone").catch(() => null)]);
		if(phoneData) renderAdminPhone(phoneData);
		const settings = await api("/api/admin/settings");
		const gpData = await api("/api/admin/guest-passes").catch(() => ({passes:[], grantable_permissions:[]}));
		byId("publicRomDownloads").checked = settings.public_rom_downloads;
        byId("browserGuests").checked = settings.browser_guests;
        byId("browserGuestsRegistered").checked = settings.browser_guests_registered;
        byId("browserGuestHourlyLimit").value = settings.browser_guest_hourly_limit;
		guestGrantablePerms = settings.guest_grantable_permissions || gpData.grantable_permissions || [];
		guestPasses = gpData.passes || [];
		if(byId("guestPermChecks")) renderPermCheckboxGrid(byId("guestPermChecks"), guestGrantablePerms, new Set(settings.guest_permissions || []));
		if(byId("gpPermChecks")) renderPermCheckboxGrid(byId("gpPermChecks"), guestGrantablePerms, new Set());
		renderGuestPasses();
		permissionNames = data.permissions;
		users = data.users;
		officialRoms = romData.roms || [];
		operationsSnapshot = opsData;
		invites = inviteData.invites || [];
		lifecycleSnapshot = lifecycleData; lifecycleFetchedAt = Date.now();
		eloGames = eloData.games || [];
		highscoreBoards = highscoreData.boards || [];
		byId("loadingCard").classList.add("hidden");
		byId("adminView").classList.remove("hidden");
		byId("logoutButton").classList.remove("hidden");
		renderInvites();
		renderUsers();
		renderRoms();
		renderEloGames();
		renderHighscoreBoards();
		renderOperations();
		renderLifecycle();
		scheduleOperationsRefresh();
	}catch(error){
		byId("loadingCard").classList.add("hidden");
		byId("deniedCard").classList.remove("hidden");
	}
}

byId("eloConfigForm").addEventListener("submit", async event => {
	event.preventDefault();
	const button=event.currentTarget.querySelector("button[type=submit]"); button.disabled=true; byId("eloMsg").textContent="";
	try{
		const result=await api("/api/admin/elo", {method:"POST",headers:{"content-type":"application/json","X-CSRF-Token":csrfToken},body:JSON.stringify({room_rom_id:byId("eloRomId").value,initial_rating:Number(byId("eloInitial").value),k_factor:Number(byId("eloK").value),enabled:byId("eloEnabled").value==="1"})});
		const index=eloGames.findIndex(item=>item.room_rom_id===result.game.room_rom_id);
		if(index>=0) eloGames[index]=result.game; else eloGames.push(result.game);
		eloGames.sort((a,b)=>(a.name||a.room_rom_id).localeCompare(b.name||b.room_rom_id));
		renderEloGames(); byId("eloMsg").textContent=`${result.game.room_rom_id}: start ${result.game.initial_rating}, K=${result.game.k_factor}, ${result.game.enabled ? "rated" : "disabled"}.`;
	}catch(error){ byId("eloMsg").textContent=error.message; }
	finally{ button.disabled=false; }
});

byId("highscoreConfigForm").addEventListener("submit", async event => {
	event.preventDefault(); const button=event.currentTarget.querySelector("button[type=submit]"); button.disabled=true; byId("highscoreMsg").textContent="";
	try{
		const result=await api("/api/admin/highscores", {method:"POST",headers:{"content-type":"application/json","X-CSRF-Token":csrfToken},body:JSON.stringify({room_rom_id:byId("scoreRomId").value,board_id:Number(byId("scoreBoardId").value),name:byId("scoreBoardName").value,sort_order:byId("scoreSort").value,unit:byId("scoreUnit").value,enabled:byId("scoreEnabled").value==="1"})});
		const b=result.board; const index=highscoreBoards.findIndex(item=>item.room_rom_id===b.room_rom_id && Number(item.board_id)===Number(b.board_id));
		if(index>=0) highscoreBoards[index]=b; else highscoreBoards.push(b); highscoreBoards.sort((a,b)=>a.room_rom_id.localeCompare(b.room_rom_id)||Number(a.board_id)-Number(b.board_id)); renderHighscoreBoards(); byId("highscoreMsg").textContent=`${b.room_rom_id} board ${b.board_id}: ${b.name}, ${b.sort_order==="low"?"lower":"higher"} is better.`;
	}catch(error){byId("highscoreMsg").textContent=error.message;} finally{button.disabled=false;}
});

byId("showTerminalInvites").addEventListener("change", renderInvites);
byId("inviteCreateForm").addEventListener("submit", async event => {
	event.preventDefault();
	const button=event.currentTarget.querySelector("button[type=submit]"); button.disabled=true; byId("inviteMsg").textContent="";
	byId("inviteSecretBox").classList.add("hidden"); byId("inviteSecretCode").textContent="";
	try{
		const result=await api("/api/admin/invites", {method:"POST",headers:{"content-type":"application/json","X-CSRF-Token":csrfToken},body:JSON.stringify({display_name:byId("inviteName").value.trim(),days:Number(byId("inviteDays").value),note:byId("inviteNote").value.trim()})});
		revealInvite(result);
		event.currentTarget.reset(); byId("inviteDays").value="7";
	}catch(error){ byId("inviteMsg").textContent=error.message; }
	finally{ button.disabled=false; }
});
byId("copyInviteCode").addEventListener("click", async()=>{
	const code=byId("inviteSecretCode").textContent; if(!code) return;
	try{ await navigator.clipboard.writeText(code); byId("inviteMsg").textContent="Invitation code copied."; }
	catch(_error){ byId("inviteMsg").textContent="Clipboard access was blocked; select and copy the code manually."; }
});
byId("userSearch").addEventListener("input", renderUsers);
byId("roleFilter").addEventListener("change", renderUsers);
byId("statusFilter").addEventListener("change", renderUsers);
byId("logoutButton").addEventListener("click", async () => {
	await api("/api/logout", {method:"POST", headers:{"X-CSRF-Token":csrfToken}});
	location.href = "/";
});
byId("refreshOps").addEventListener("click", async () => { await refreshOperations(true); await refreshLifecycle(true); });
document.addEventListener("visibilitychange", () => { if(!document.hidden) refreshOperations(false); });

initialize();

async function fileToBase64(file){
	return new Promise((resolve, reject) => {
		const reader = new FileReader();
		reader.onerror = () => reject(new Error("Unable to read ROM file."));
		reader.onload = () => {
			const value = String(reader.result || "");
			const comma = value.indexOf(",");
			if(comma < 0) reject(new Error("Unable to encode ROM file."));
			else resolve(value.slice(comma + 1));
		};
		reader.readAsDataURL(file);
	});
}

function formatBytes(value){
	const bytes = Number(value) || 0;
	if(bytes < 1024) return `${bytes} B`;
	if(bytes < 1024 * 1024) return `${(bytes / 1024).toFixed(1)} KiB`;
	return `${(bytes / (1024 * 1024)).toFixed(2)} MiB`;
}

async function inspectUzeReleaseMarker(file){
	if(!file || !file.name.toLowerCase().endsWith(".uze")) return null;
	const bytes = new Uint8Array(await file.arrayBuffer());
	if(bytes.length < 512 || String.fromCharCode(...bytes.slice(0,6)) !== "UZEBOX") throw new Error("Selected .UZE has an invalid UZEBOX header.");
	const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
	const programSize = view.getUint32(8, true);
	const end = Math.min(bytes.length, 512 + programSize);
	const magic = [85,90,82,79,77,73,68,49]; // UZROMID1
	const found=[];
	for(let pos=512; pos+20<=end; pos++){
		let match=true; for(let i=0;i<8;i++) if(bytes[pos+i]!==magic[i]){ match=false; break; }
		if(!match) continue;
		let roomId=""; for(let i=0;i<8;i++){ const c=bytes[pos+8+i]; if(c<0x20 || c>0x7e) throw new Error("Selected .UZE has an invalid UzeNet ROM marker."); roomId+=String.fromCharCode(c); }
		const build=view.getUint32(pos+16,true); if(build<1) throw new Error("Selected .UZE has an invalid UzeNet ROM build.");
		found.push({room_rom_id:roomId,build});
	}
	if(!found.length) return null;
	const first=found[0];
	if(found.some(item=>item.room_rom_id!==first.room_rom_id || item.build!==first.build)) throw new Error("Selected .UZE contains conflicting UzeNet ROM markers.");
	return first;
}

let officialRoms = [];

function romInput(value, maxLength, className=""){
	const input = document.createElement("input");
	input.className = `in ${className}`.trim();
	input.value = value || "";
	if(maxLength) input.maxLength = maxLength;
	return input;
}

function renderRoms(){
	const list = byId("romList");
	list.replaceChildren();
	for(const rom of officialRoms){
		const card = document.createElement("section");
		card.className = "adminRom";
		const fields = document.createElement("div");
		fields.className = "adminRomEditGrid";

		const idWrap = document.createElement("label"); idWrap.className = "lblBlock";
		idWrap.append("Room ROM ID");
		const roomId = romInput(rom.room_rom_id, 8, "codeInput"); roomId.minLength = 8;
		idWrap.appendChild(roomId);

		const titleWrap = document.createElement("label"); titleWrap.className = "lblBlock";
		titleWrap.append("Title"); const title = romInput(rom.title, 80); titleWrap.appendChild(title);

		const buildWrap = document.createElement("label"); buildWrap.className = "lblBlock";
		buildWrap.append("Build"); const build = romInput(String(rom.build || 1), 10); build.type = "number"; build.min = "1"; build.max = "4294967295"; buildWrap.appendChild(build);

		const versionWrap = document.createElement("label"); versionWrap.className = "lblBlock";
		versionWrap.append("Version"); const version = romInput(rom.version, 32); versionWrap.appendChild(version);

		const fileNameWrap = document.createElement("label"); fileNameWrap.className = "lblBlock";
		fileNameWrap.append("Download filename"); const fileName = romInput(rom.file_name, 120); fileNameWrap.appendChild(fileName);

		const descWrap = document.createElement("label"); descWrap.className = "lblBlock adminRomWide";
		descWrap.append("Description"); const description = romInput(rom.description, 240); descWrap.appendChild(description);

		const notesWrap = document.createElement("label"); notesWrap.className = "lblBlock adminRomWide";
		notesWrap.append("Release notes"); const releaseNotes = document.createElement("textarea"); releaseNotes.className="in"; releaseNotes.maxLength=1000; releaseNotes.rows=3; releaseNotes.value=rom.release_notes || ""; notesWrap.appendChild(releaseNotes);

		const replacementWrap = document.createElement("label"); replacementWrap.className = "lblBlock adminRomWide";
		replacementWrap.append("Replace file (optional)");
		const replacement = document.createElement("input"); replacement.className = "in"; replacement.type = "file"; replacement.accept = ".uze,.hex,.bin";
		replacementWrap.appendChild(replacement);
		replacement.addEventListener("change", async()=>{
			try{
				const marker=await inspectUzeReleaseMarker(replacement.files[0]);
				if(marker){ roomId.value=marker.room_rom_id; build.value=String(marker.build); byId("romMsg").textContent=`Detected ${marker.room_rom_id} build ${marker.build} from replacement UZE.`; }
			}catch(error){ byId("romMsg").textContent=error.message; replacement.value=""; }
		});
		const channelWrap = document.createElement("label"); channelWrap.className = "romField"; channelWrap.textContent = "Release tier";
		const channelSel = document.createElement("select"); channelSel.className = "in";
		for(const [val, lbl] of [["official", "Official"], ["experimental", "WIP / Experimental"]]){
			const o = document.createElement("option"); o.value = val; o.textContent = lbl; channelSel.appendChild(o);
		}
		channelSel.value = rom.channel || "official"; channelWrap.appendChild(channelSel);
		const categoryWrap = document.createElement("label"); categoryWrap.className = "romField"; categoryWrap.textContent = "Category";
		const categorySel = document.createElement("select"); categorySel.className = "in";
		for(const [val, lbl] of [["games", "Games"], ["apps", "Apps & Tools"], ["emulators", "Emulators"]]){
			const o = document.createElement("option"); o.value = val; o.textContent = lbl; categorySel.appendChild(o);
		}
		categorySel.value = rom.category || "games"; categoryWrap.appendChild(categorySel);
		fields.append(idWrap, titleWrap, buildWrap, versionWrap, channelWrap, categoryWrap, fileNameWrap, descWrap, notesWrap, replacementWrap);

		const meta = document.createElement("div"); meta.className = "hint romMeta";
		meta.classList.add(rom.published ? "romPublished" : "romUnpublished");
		meta.textContent = `${rom.published ? "PUBLISHED" : "UNPUBLISHED"} · ${(rom.channel || "official").toUpperCase()} · ${rom.category || "games"} · Build ${rom.build} · ${rom.updater_compatible ? "Updater ready" : "Web only"} · ${formatBytes(rom.file_size)} · SHA-256 ${rom.sha256.slice(0,16)}… · Updated ${formatTime(rom.updated_at)} · Room hex ${rom.room_rom_id_hex}`;

		const actions = document.createElement("div"); actions.className = "romActions";
		const save = document.createElement("button"); save.className = "btn primary"; save.type = "button"; save.textContent = "Update";
		const download = document.createElement("a"); download.className = "btn"; download.href = rom.download_url; download.textContent = "Download";
		const publish = document.createElement("button"); publish.className = "btn"; publish.type = "button"; publish.textContent = rom.published ? "Unpublish" : "Publish";
		const remove = document.createElement("button"); remove.className = "btn"; remove.type = "button"; remove.textContent = "Delete permanently";
		actions.append(save, download, publish, remove);

		save.addEventListener("click", async () => {
			save.disabled = true; byId("romMsg").textContent = "";
			try{
				const body = {room_rom_id:roomId.value, build:Number(build.value), title:title.value, version:version.value, channel:channelSel.value, category:categorySel.value, description:description.value, release_notes:releaseNotes.value, file_name:fileName.value};
				if(replacement.files[0]) body.file_base64 = await fileToBase64(replacement.files[0]);
				const result = await api(`/api/admin/roms/${rom.id}`, {method:"PUT", headers:{"content-type":"application/json", "X-CSRF-Token":csrfToken}, body:JSON.stringify(body)});
				const index = officialRoms.findIndex(item => item.id === rom.id); if(index >= 0) officialRoms[index] = result.rom;
				byId("romMsg").textContent = `${result.rom.title} updated.`; renderRoms();
			}catch(error){ byId("romMsg").textContent = error.message; save.disabled = false; }
		});
		publish.addEventListener("click", async () => {
			publish.disabled = true;
			try{
				const result = await api(`/api/admin/roms/${rom.id}/publish`, {method:"POST", headers:{"content-type":"application/json", "X-CSRF-Token":csrfToken}, body:JSON.stringify({published:!rom.published})});
				const index = officialRoms.findIndex(item => item.id === rom.id); if(index >= 0) officialRoms[index] = result.rom;
				byId("romMsg").textContent = `${result.rom.title} ${result.rom.published ? "published" : "unpublished"}.`; renderRoms();
			}catch(error){ byId("romMsg").textContent = error.message; publish.disabled=false; }
		});

		remove.addEventListener("click", async () => {
			if(!confirm(`Permanently delete ${rom.title} and all retained releases? This cannot be undone.`)) return;
			remove.disabled = true;
			try{
				await api(`/api/admin/roms/${rom.id}`, {method:"DELETE", headers:{"X-CSRF-Token":csrfToken}});
				officialRoms = officialRoms.filter(item => item.id !== rom.id); byId("romMsg").textContent = `${rom.title} removed.`; renderRoms();
			}catch(error){ byId("romMsg").textContent = error.message; remove.disabled = false; }
		});

		const history = document.createElement("details"); history.className="romReleaseHistory";
		const summary = document.createElement("summary"); summary.textContent=`Release history (${(rom.releases || []).length})`; history.appendChild(summary);
		for(const rel of (rom.releases || [])){
			const row=document.createElement("div"); row.className="romReleaseRow";
			const info=document.createElement("div"); info.className="romReleaseInfo";
			const current = rel.sha256 === rom.sha256 && Number(rel.build) === Number(rom.build);
			const headline=document.createElement("div");
			const strong=document.createElement("strong"); strong.textContent=`Build ${rel.build}${current ? " · CURRENT" : ""}`; headline.append(strong, ` · ${rel.version || "Unversioned"} · ${rel.file_name} · ${formatBytes(rel.file_size)} · ${formatTime(rel.created_at)}`);
			const hash=document.createElement("div"); hash.textContent=`SHA-256 ${rel.sha256.slice(0,16)}…`; info.append(headline,hash);
			if(rel.release_notes){ const notes=document.createElement("div"); notes.className="romReleaseNotes"; notes.textContent=rel.release_notes; info.appendChild(notes); }
			const buttons=document.createElement("div"); buttons.className="romReleaseButtons";
			const dl=document.createElement("a"); dl.className="btn"; dl.href=rel.download_url; dl.textContent="Download"; buttons.appendChild(dl);
			if(!current){
				const select=document.createElement("button"); select.className="btn"; select.type="button"; select.textContent="Select";
				select.addEventListener("click", async()=>{
					if(!confirm(`Select build ${rel.build} as the current official release? Clients on a higher build will not automatically downgrade.`)) return;
					select.disabled=true;
					try{
						const result=await api(`/api/admin/roms/${rom.id}/releases/${rel.id}/select`, {method:"POST", headers:{"X-CSRF-Token":csrfToken}});
						const index=officialRoms.findIndex(item=>item.id===rom.id); if(index>=0) officialRoms[index]=result.rom;
						byId("romMsg").textContent=`${result.rom.title} now points to build ${result.rom.build}.`; renderRoms();
					}catch(error){ byId("romMsg").textContent=error.message; select.disabled=false; }
				});
				buttons.appendChild(select);
				const prune=document.createElement("button"); prune.className="btn"; prune.type="button"; prune.textContent="Delete release";
				prune.addEventListener("click", async()=>{
					if(!confirm(`Permanently delete retained build ${rel.build}?`)) return;
					prune.disabled=true;
					try{
						const result=await api(`/api/admin/roms/${rom.id}/releases/${rel.id}`, {method:"DELETE", headers:{"X-CSRF-Token":csrfToken}});
						const index=officialRoms.findIndex(item=>item.id===rom.id); if(index>=0) officialRoms[index]=result.rom;
						byId("romMsg").textContent=`Retained build ${rel.build} deleted.`; renderRoms();
					}catch(error){ byId("romMsg").textContent=error.message; prune.disabled=false; }
				});
				buttons.appendChild(prune);
			}
			row.append(info,buttons); history.appendChild(row);
		}
		card.append(fields, meta, actions, history); list.appendChild(card);
	}
	if(!officialRoms.length){ const empty=document.createElement("p"); empty.className="small"; empty.textContent="No official ROMs are published yet."; list.appendChild(empty); }
}

byId("romFile").addEventListener("change", async()=>{
	try{
		const marker=await inspectUzeReleaseMarker(byId("romFile").files[0]);
		if(marker){
			byId("romId").value=marker.room_rom_id; byId("romBuild").value=String(marker.build);
			byId("romMsg").textContent=`Detected ${marker.room_rom_id} build ${marker.build} from UZE.`;
		}
	}catch(error){ byId("romMsg").textContent=error.message; byId("romFile").value=""; }
});

byId("romCreateForm").addEventListener("submit", async event => {
	event.preventDefault(); byId("romMsg").textContent = "";
	const form = event.currentTarget;
	const button = form.querySelector("button[type=submit]"); button.disabled = true;
	try{
		const file = byId("romFile").files[0]; if(!file) throw new Error("Choose a ROM file.");
		const result = await api("/api/admin/roms", {method:"POST", headers:{"content-type":"application/json", "X-CSRF-Token":csrfToken}, body:JSON.stringify({
			room_rom_id:byId("romId").value, build:Number(byId("romBuild").value), title:byId("romTitle").value, version:byId("romVersion").value,
			channel:byId("romChannel") ? byId("romChannel").value : "experimental", category:byId("romCategory") ? byId("romCategory").value : "games",
			description:byId("romDescription").value, release_notes:byId("romReleaseNotes").value, file_name:file.name, file_base64:await fileToBase64(file)
		})});
		result.rom.releases = result.rom.releases || []; officialRoms.push(result.rom); officialRoms.sort((a,b)=>a.title.localeCompare(b.title));
		form.reset(); byId("romMsg").textContent = `${result.rom.title} added to the official ROM set.`; renderRoms();
	}catch(error){ byId("romMsg").textContent = error.message; }
	finally{ button.disabled = false; }
});

function renderAdminPhone(data){
	if(!data || !data.trunk || !byId("adminPhoneForm")) return;
	const t = data.trunk;
	byId("adminPhoneEnabled").value = t.enabled ? "1" : "0";
	byId("adminPhoneProvider").value = t.provider_label || "VoIP.ms";
	byId("adminPhoneHost").value = t.sip_host || "";
	byId("adminPhonePort").value = String(t.sip_port || 5060);
	byId("adminPhoneUser").value = t.sip_username || "";
	byId("adminPhonePass").value = "";
	byId("adminPhonePass").placeholder = t.has_password ? "Saved (leave blank to keep)" : "Enter SIP password";
	byId("adminPhoneCallerId").value = t.caller_id || "";
	byId("adminPhoneDailySec").value = String(t.daily_limit_sec ?? 300);
	byId("adminPhoneMaxCallSec").value = String(t.max_call_sec ?? 180);
	byId("adminPhoneMaxConc").value = String(t.max_concurrent ?? 2);
	byId("adminPhoneAllowed").value = t.allowed_prefixes || "";
	byId("adminPhoneBlocked").value = t.blocked_prefixes || "";
	const s = data.summary || {};
	byId("adminPhoneSummary").textContent =
		`UTC ${s.usage_date || "today"}: ${s.total_calls_today || 0} calls · ${s.total_seconds_today || 0}s across ${s.users_today || 0} user(s) · ${s.personal_sip_users || 0} user(s) with personal BYO SIP.`;
}

if(byId("adminPhoneForm")){
	byId("adminPhoneForm").addEventListener("submit", async event => {
		event.preventDefault();
		const button = event.currentTarget.querySelector("button[type=submit]");
		button.disabled = true;
		byId("adminPhoneMsg").textContent = "";
		try{
			const result = await api("/api/admin/phone", {
				method:"PUT",
				headers:{"content-type":"application/json", "X-CSRF-Token":csrfToken},
				body:JSON.stringify({
					enabled:byId("adminPhoneEnabled").value === "1",
					provider_label:byId("adminPhoneProvider").value.trim(),
					sip_host:byId("adminPhoneHost").value.trim(),
					sip_port:Number(byId("adminPhonePort").value),
					sip_username:byId("adminPhoneUser").value.trim(),
					sip_password:byId("adminPhonePass").value,
					caller_id:byId("adminPhoneCallerId").value.trim(),
					daily_limit_sec:Number(byId("adminPhoneDailySec").value),
					max_call_sec:Number(byId("adminPhoneMaxCallSec").value),
					max_concurrent:Number(byId("adminPhoneMaxConc").value),
					allowed_prefixes:byId("adminPhoneAllowed").value.trim(),
					blocked_prefixes:byId("adminPhoneBlocked").value.trim()
				})
			});
			renderAdminPhone(result);
			byId("adminPhoneMsg").textContent = "Shared phone trunk settings saved.";
		}catch(error){
			byId("adminPhoneMsg").textContent = error.message;
		}finally{
			button.disabled = false;
		}
	});
}
