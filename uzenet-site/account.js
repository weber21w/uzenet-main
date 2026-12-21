const byId = id => document.getElementById(id);
let csrfToken = "";
let devices = [];

async function api(path, options={}){
	const response = await fetch(path, {credentials:"include", ...options});
	const result = await response.json().catch(() => ({}));
	if(!response.ok) throw Object.assign(new Error(result.error || `HTTP ${response.status}`), {status:response.status});
	return result;
}

function formatTime(value){
	return value ? new Date(value * 1000).toLocaleString() : "Never";
}

function renderPermissions(permissions){
	const labels = {
		"room.use":"Rooms",
		"radio.use":"UzeNet Radio",
		"chat.use":"Chat",
		"gameplay.use":"Gameplay",
		"matchmaking.use":"Matchmaking",
		"sideload.use":"Sideload / files",
		"updater.use":"ROM updater",
		"lichess.use":"Lichess chess",
		"roms.download":"ROM downloads",
		"scores.submit":"Score submission",
		"phone.use":"Phone",
		"external.proxy":"External proxy",
		"ssh.use":"SSH",
		"browser.use":"Web browser",
		"developer.upload":"Developer upload",
		"admin.access":"Administration"
	};
	byId("permissionList").replaceChildren(...permissions.map(permission => {
		const tag = document.createElement("span");
		tag.className = "permission";
		tag.textContent = labels[permission] || permission;
		return tag;
	}));
}

function renderDevices(){
	const list = byId("deviceList");
	list.replaceChildren();
	if(!devices.length){
		const empty = document.createElement("p");
		empty.className = "small";
		empty.textContent = "No enrolled devices.";
		list.appendChild(empty);
		return;
	}
	for(const device of devices){
		const row = document.createElement("div");
		row.className = "deviceRow";
		const detail = document.createElement("div");
		const name = document.createElement("strong");
		name.textContent = device.label;
		const meta = document.createElement("div");
		meta.className = "hint";
		let sslState;
		if(device.invite_state === "enrolling")
			sslState = device.replaces_device_code_id ? "Replacement credential pending" : "Enrollment pending";
		else
			sslState = device.ssl_associated ? "Certificate enrolled" : "Enrollment incomplete";
		const expiry = device.not_after_at ? ` · Expires: ${formatTime(device.not_after_at)}` : "";
		const replacement = device.replacement_pending ? " · Replacement in progress" : "";
		let renewal = "";
		if(device.renewal_state === "expired") renewal = " · CERTIFICATE EXPIRED — request a recovery invite";
		else if(device.renewal_state === "renew_now") renewal = ` · Renewal recommended (${device.days_remaining} days)`;
		meta.textContent = `${sslState}${replacement}${expiry}${renewal} · Last used: ${formatTime(device.last_used_at)}`;
        const serial = document.createElement("div");
        serial.className = "hint";
        serial.textContent = `Certificate serial: ${device.certificate_serial || "Unknown"}`;
        serial.style.overflowWrap = "anywhere";
        detail.append(name, meta, serial);
        const rename = document.createElement("button");
        rename.className = "btn";
        rename.type = "button";
        rename.textContent = "Rename";
        rename.addEventListener("click", async () => {
            const label = prompt("Name this device (1-40 characters):", device.label);
            if(label === null) return;
            rename.disabled = true;
            try{
                await api(`/api/device-codes/${device.id}`, {
                    method:"PATCH",
                    headers:{"Content-Type":"application/json", "X-CSRF-Token":csrfToken},
                    body:JSON.stringify({label})
                });
                await loadDevices();
                byId("accountMsg").textContent = "Device name updated.";
            }catch(error){
                byId("accountMsg").textContent = error.message;
                rename.disabled = false;
            }
        });
		const revoke = document.createElement("button");
		revoke.className = "btn danger";
		revoke.type = "button";
		revoke.textContent = "Revoke";
		revoke.addEventListener("click", async () => {
			let warning = `Revoke ${device.label}? This device will no longer authenticate to UzeNet.`;
			if(device.invite_state === "enrolling")
				warning = `Cancel pending enrollment for ${device.label}? Its invitation will also be revoked.`;
			else if(device.replacement_pending)
				warning = `Revoke ${device.label}? This also cancels its pending replacement.`;
			if(!window.confirm(warning)) return;
			revoke.disabled = true;
			try{
				await api(`/api/device-codes/${device.id}`, {
					method:"DELETE",
					headers:{"X-CSRF-Token":csrfToken}
				});
				devices = devices.filter(item => item.id !== device.id);
				renderDevices();
				await loadDevelopmentCertificates();
				byId("accountMsg").textContent = `${device.label} was revoked.`;
			}catch(error){
				byId("accountMsg").textContent = error.message;
				revoke.disabled = false;
			}
		});
		const actions = document.createElement("div"); actions.className = "deviceActions";
        actions.append(rename, revoke); row.append(detail, actions);
		list.appendChild(row);
	}
}

async function loadDevices(){
	const data = await api("/api/device-codes", {cache:"no-store"});
	devices = data.devices;
	renderDevices();
}

let developmentBusy = false;
async function loadDevelopmentCertificates(){
	const {slots} = await api('/api/account/development-certificates', {cache:'no-store'});
	const list = byId('developmentCertificates');
	list.replaceChildren();
	for(const slot of slots){
		const row = document.createElement('div'); row.className = 'deviceRow';
		const detail = document.createElement('div');
		const name = document.createElement('strong'); name.textContent = slot.label;
		const meta = document.createElement('div'); meta.className = 'hint';
		meta.textContent = slot.status === 'ready' ? `Ready · Expires ${formatTime(slot.expires_at)}` :
			(slot.status === 'not_created' ? 'Ready to create on download' : `${slot.status} · Download to replace`);
		detail.append(name, meta);
		const actions = document.createElement('div');
		const download = document.createElement('button'); download.type = 'button'; download.className = 'btn';
		download.textContent = 'Download'; download.disabled = developmentBusy;
		download.onclick = () => developmentAction(`${slot.slot}/download`, 'POST', `CUEX-${slot.slot}.zip`);
		const revoke = document.createElement('button'); revoke.type = 'button'; revoke.className = 'btn danger';
		revoke.textContent = 'Revoke'; revoke.disabled = developmentBusy || slot.status !== 'ready';
		revoke.onclick = () => {
			if(confirm(`Revoke ${slot.label}? Its current certificate will stop working.`))
				developmentAction(String(slot.slot), 'DELETE');
		};
		actions.append(download, revoke); row.append(detail, actions); list.append(row);
	}
}

async function developmentAction(suffix, method, filename){
	if(developmentBusy) return;
	developmentBusy = true;
	byId('downloadDevelopmentCertificates').disabled = true;
	byId('developmentCertificates').querySelectorAll('button').forEach(button => button.disabled = true);
	byId('developmentMsg').textContent = filename ? 'Preparing your certificates…' : 'Revoking certificate…';
	try{
		const response = await fetch(`/api/account/development-certificates/${suffix}`, {
			method, credentials:'include', cache:'no-store', headers:{'X-CSRF-Token':csrfToken}
		});
		if(!response.ok){ const error = await response.json(); throw new Error(error.error || 'Request failed.'); }
		if(filename){
			const url = URL.createObjectURL(await response.blob());
			const link = document.createElement('a'); link.href = url; link.download = filename;
			document.body.append(link); link.click(); link.remove();
			setTimeout(() => URL.revokeObjectURL(url), 60000);
		}
		byId('developmentMsg').textContent = filename ? 'Download ready. Extract the ZIP and follow README.txt.' : 'Certificate revoked. Download this slot for a replacement.';
	}catch(error){ byId('developmentMsg').textContent = error.message; }
	finally{
		developmentBusy = false; byId('downloadDevelopmentCertificates').disabled = false;
		try{ await Promise.all([loadDevelopmentCertificates(), loadDevices()]); }
		catch(error){ byId('developmentMsg').textContent += ` Status refresh failed: ${error.message}`; }
	}
}

byId('downloadDevelopmentCertificates').onclick = () => developmentAction('download', 'POST', 'CUEX-development.zip');

function renderLichess(data){
	const connected = Boolean(data.connected);
	byId("lichessDisconnected").classList.toggle("hidden", connected);
	byId("lichessConnected").classList.toggle("hidden", !connected);
	byId("lichessUsername").textContent = connected ? data.account.lichess_username : "";
	const usingDefault = !connected && Boolean(data.default_available);
	byId("lichessDefaultNotice").classList.toggle("hidden", !usingDefault);
	byId("lichessDefaultUsername").textContent = usingDefault ? data.default_username : "";
}

async function loadLichess(){
	renderLichess(await api("/api/lichess", {cache:"no-store"}));
}

function formatDurationMMSS(sec){
	const s = Math.max(0, Math.floor(Number(sec) || 0));
	const m = Math.floor(s / 60);
	const r = s % 60;
	return `${m}:${String(r).padStart(2, "0")}`;
}

function renderPhone(data){
	const allowed = Boolean(data && data.allowed);
	const connected = Boolean(data && data.connected && data.personal_sip);
	const shared = Boolean(data && data.shared_available);
	byId("phoneDeniedNotice").classList.toggle("hidden", allowed);
	byId("phoneDeniedNotice").textContent = allowed ? "" : (data && data.is_guest
		? "Guest accounts cannot place PSTN phone calls."
		: "Phone calling permission is not enabled on this account.");
	byId("phoneSipForm").classList.toggle("hidden", !allowed);
	byId("phoneConnected").classList.toggle("hidden", !connected);
	byId("phoneSharedNotice").classList.toggle("hidden", !shared || connected);
	if(connected){
		const p = data.personal_sip;
		byId("phonePersonalSummary").textContent = `${p.provider_label || p.sip_host} (${p.sip_username}@${p.sip_host}:${p.sip_port})`;
		byId("phoneProvider").value = p.provider_label || "";
		byId("phoneSipHost").value = p.sip_host || "";
		byId("phoneSipPort").value = String(p.sip_port || 5060);
		byId("phoneSipUser").value = p.sip_username || "";
		byId("phoneCallerId").value = p.caller_id || "";
		byId("phoneSipPass").required = false;
		byId("phoneSipPass").placeholder = "Leave blank to keep saved password";
	}else{
		byId("phoneSipPass").required = true;
		byId("phoneSipPass").placeholder = "Encrypted at rest; never displayed again";
	}
	if(shared && !connected){
		byId("phoneQuotaSummary").textContent =
			`${data.shared_provider || "Shared trunk"}: ${formatDurationMMSS(data.remaining_today_sec)} of ${formatDurationMMSS(data.daily_limit_sec)} remaining today (UTC).`;
		byId("phoneQuotaDetail").textContent =
			`Up to ${formatDurationMMSS(data.max_call_sec)} per call. Add your own SIP details below to use your own plan instead.`;
	}
}

async function loadPhone(){
	renderPhone(await api("/api/phone", {cache:"no-store"}));
}

function renderElo(ratings){
	const list=byId("eloList");
	list.replaceChildren();
	if(!ratings.length){ const p=document.createElement("p"); p.className="small"; p.textContent="No rated games yet."; list.appendChild(p); return; }
	for(const rating of ratings){
		const row=document.createElement("div"); row.className="deviceRow";
		const detail=document.createElement("div");
		const name=document.createElement("strong"); name.textContent=rating.name;
		const meta=document.createElement("div"); meta.className="hint";
		meta.textContent=`${rating.room_rom_id} · ${rating.games} games · ${rating.wins}W ${rating.losses}L ${rating.draws}D · Peak ${rating.peak_rating}`;
		detail.append(name,meta);
		const score=document.createElement("strong"); score.textContent=String(rating.rating); score.title="Elo rating";
		row.append(detail,score); list.appendChild(row);
	}
}

async function loadElo(){
	const data=await api("/api/account/elo", {cache:"no-store"});
	renderElo(data.ratings || []);
}

function renderHighScores(boards){
	const list=byId("highscoreList"); list.replaceChildren();
	if(!boards.length){ const p=document.createElement("p"); p.className="small"; p.textContent="No high scores yet."; list.appendChild(p); return; }
	for(const board of boards){
		const row=document.createElement("div"); row.className="deviceRow";
		const detail=document.createElement("div"); const name=document.createElement("strong"); name.textContent=`${board.game_name} — ${board.name}`;
		const meta=document.createElement("div"); meta.className="hint"; meta.textContent=`${board.room_rom_id} · Board ${board.board_id} · ${board.submissions} distinct submission${board.submissions===1?"":"s"}`; detail.append(name,meta);
		const score=document.createElement("strong"); score.textContent=board.unit ? `${board.best_score} ${board.unit}` : String(board.best_score);
		row.append(detail,score); list.appendChild(row);
	}
}

async function loadHighScores(){ const data=await api("/api/account/highscores", {cache:"no-store"}); renderHighScores(data.boards || []); }

async function initialize(){
	try{
		const me = await api("/api/me");
		csrfToken = me.csrf_token;
		byId("accountHideOnline").checked = me.hide_online_status === true;
		byId("accountFujinetName").value = me.fujinet_name || "";
	byId("accountName").textContent = me.display_name;
		byId("accountName10").value = me.display_name_10 || me.display_name.slice(0,10);
		byId("accountName7").value = me.display_name_7 || me.display_name.slice(0,7);
		byId("accountName4").value = me.display_name_4 || me.display_name.slice(0,4);
		renderPermissions(me.permissions);
		byId("navAdmin").classList.toggle("hidden", !me.is_admin);
		byId("loadingCard").classList.add("hidden");
		byId("accountView").classList.remove("hidden");
		byId("logoutButton").classList.remove("hidden");
        try{
            const recoveryCode = sessionStorage.getItem("uzenet.signupRecoveryCode");
            if(recoveryCode){
                byId("accountRecoveryCode").textContent = recoveryCode;
                byId("accountRecoveryBox").classList.remove("hidden");
                sessionStorage.removeItem("uzenet.signupRecoveryCode");
                byId("accountMsg").textContent = "Welcome! Your account is ready. Save your recovery code somewhere private.";
                byId("accountRecoveryBox").scrollIntoView({block:"center"});
            }
        }catch{ /* Account access still works when browser storage is disabled. */ }
        const results = await Promise.allSettled([loadTimezone(), loadDevices(), loadDevelopmentCertificates(), loadEnrollmentInvites(), loadHighScores(), loadElo(), loadLichess(), loadPhone()]);
		const failed = results.find(result => result.status === "rejected");
		if(failed) byId("accountMsg").textContent = `Some account details could not load: ${failed.reason.message}`;
	}catch(error){
		byId("loadingCard").classList.add("hidden");
		for(const id of ["accountView", "navAdmin", "logoutButton"]) byId(id).classList.add("hidden");
		byId("signinCard").classList.remove("hidden");
	}
}

byId("presenceForm").addEventListener("submit", async event => {
	event.preventDefault();
	const button = event.submitter;
	button.disabled = true;
	try{
		const result = await api("/api/account/presence", {method:"PUT",
			headers:{"content-type":"application/json", "X-CSRF-Token":csrfToken},
			body:JSON.stringify({hide_online_status:byId("accountHideOnline").checked})});
		byId("presenceMsg").textContent = result.hide_online_status
			? "Saved. You are hidden from the public online list."
			: "Saved. Your online status is visible.";
		window.dispatchEvent(new Event("uzenet-presence-changed"));
	}catch(error){ byId("presenceMsg").textContent = error.message; }
	finally{ button.disabled = false; }
});

async function loadTimezone(){
    const data = await api('/api/account/timezone', {cache:'no-store'});
    byId('accountTimezone').replaceChildren(...data.timezones.map(zone => {
        const option = document.createElement('option');
        option.value = zone; option.textContent = zone.replaceAll('_', ' ');
        return option;
    }));
    byId('accountTimezone').value = data.timezone;
    byId('accountTimezone').disabled = byId('saveTimezone').disabled = false;
}

byId('timezoneForm').addEventListener('submit', async event => {
    event.preventDefault();
    byId('saveTimezone').disabled = true;
    try{
        await api('/api/account/timezone', {method:'PUT',
            headers:{'content-type':'application/json', 'X-CSRF-Token':csrfToken},
            body:JSON.stringify({timezone:byId('accountTimezone').value})});
        byId('timezoneMsg').textContent = 'Timezone saved. Your radio updates within 30 seconds.';
    }catch(error){ byId('timezoneMsg').textContent = error.message; }
    finally{ byId('saveTimezone').disabled = false; }
});

byId("gameNamesForm").addEventListener("submit", async event => {
	event.preventDefault();
	const button = event.submitter;
	button.disabled = true;
	byId("gameNamesMsg").textContent = "";
	try{
		const result = await api("/api/account/names", {
			method:"PUT",
			headers:{"content-type":"application/json", "X-CSRF-Token":csrfToken},
			body:JSON.stringify({
				display_name_10:byId("accountName10").value.trim(),
				display_name_7:byId("accountName7").value.trim(),
				fujinet_name:byId("accountFujinetName").value.trim(),
				display_name_4:byId("accountName4").value.trim()
			})
		});
		byId("accountName10").value = result.display_name_10;
		byId("accountName7").value = result.display_name_7;
		byId("accountFujinetName").value = result.fujinet_name || "";
		byId("accountName4").value = result.display_name_4;
		byId("gameNamesMsg").textContent = "Game display names saved.";
	}catch(error){
		byId("gameNamesMsg").textContent = error.message;
	}finally{
		button.disabled = false;
	}
});

byId("lichessForm").addEventListener("submit", async event => {
	event.preventDefault();
	const button = event.submitter;
	button.disabled = true;
	byId("lichessMsg").textContent = "";
	try{
		const result = await api("/api/lichess", {
			method:"POST",
			headers:{"content-type":"application/json", "X-CSRF-Token":csrfToken},
			body:JSON.stringify({token:byId("lichessToken").value.trim()})
		});
		byId("lichessToken").value = "";
		renderLichess(result);
		byId("lichessMsg").textContent = "Lichess account connected.";
	}catch(error){
		byId("lichessMsg").textContent = error.message;
	}finally{
		button.disabled = false;
	}
});

byId("disconnectLichessButton").addEventListener("click", async event => {
	const button = event.currentTarget;
	button.disabled = true;
	byId("lichessMsg").textContent = "";
	try{
		await api("/api/lichess", {
			method:"DELETE",
			headers:{"X-CSRF-Token":csrfToken}
		});
		await loadLichess();
		byId("lichessMsg").textContent = "Lichess account disconnected.";
	}catch(error){
		byId("lichessMsg").textContent = error.message;
	}finally{
		button.disabled = false;
	}
});

byId("phoneSipForm").addEventListener("submit", async event => {
	event.preventDefault();
	const button = event.submitter;
	button.disabled = true;
	byId("phoneMsg").textContent = "";
	try{
		await api("/api/phone/sip", {
			method:"POST",
			headers:{"content-type":"application/json", "X-CSRF-Token":csrfToken},
			body:JSON.stringify({
				provider_label:byId("phoneProvider").value.trim(),
				sip_host:byId("phoneSipHost").value.trim(),
				sip_port:Number(byId("phoneSipPort").value),
				sip_username:byId("phoneSipUser").value.trim(),
				sip_password:byId("phoneSipPass").value,
				caller_id:byId("phoneCallerId").value.trim()
			})
		});
		byId("phoneSipPass").value = "";
		await loadPhone();
		byId("phoneMsg").textContent = "Personal SIP credentials saved and encrypted.";
	}catch(error){
		byId("phoneMsg").textContent = error.message;
	}finally{
		button.disabled = false;
	}
});

byId("disconnectPhoneSipButton").addEventListener("click", async event => {
	const button = event.currentTarget;
	button.disabled = true;
	byId("phoneMsg").textContent = "";
	try{
		await api("/api/phone/sip", {
			method:"DELETE",
			headers:{"X-CSRF-Token":csrfToken}
		});
		byId("phoneSipForm").reset();
		byId("phoneSipPort").value = "5060";
		await loadPhone();
		byId("phoneMsg").textContent = "Personal SIP disconnected.";
	}catch(error){
		byId("phoneMsg").textContent = error.message;
	}finally{
		button.disabled = false;
	}
});

byId("rotateRecoveryButton").addEventListener("click", async event => {
	const button = event.currentTarget;
	button.disabled = true;
	byId("accountMsg").textContent = "";
	try{
		const result = await api("/api/recovery-code", {
			method:"POST",
			headers:{"X-CSRF-Token":csrfToken}
		});
		byId("accountRecoveryCode").textContent = result.recovery_code;
		byId("accountRecoveryBox").classList.remove("hidden");
	}catch(error){
		byId("accountMsg").textContent = error.message;
	}finally{
		button.disabled = false;
	}
});


byId("revokeAllDevicesButton").addEventListener("click", async event => {
	if(!devices.length){ byId("accountMsg").textContent="There are no enrolled devices to revoke."; return; }
	if(!confirm("Revoke every device and development certificate for this account? Consoles must enroll again; emulator slots can download replacements.")) return;
	const button=event.currentTarget; button.disabled=true; byId("accountMsg").textContent="";
	try{
		const result=await api("/api/device-codes", {method:"DELETE",headers:{"X-CSRF-Token":csrfToken}});
		devices=[]; renderDevices(); await loadDevelopmentCertificates(); byId("accountMsg").textContent=`Revoked ${result.revoked} device${result.revoked===1?"":"s"}.`;
	}catch(error){ byId("accountMsg").textContent=error.message; }
	finally{ button.disabled=false; }
});

byId("logoutButton").addEventListener("click", async () => {
	await api("/api/logout", {method:"POST", headers:{"X-CSRF-Token":csrfToken}});
	location.href = "/";
});

initialize();


async function loadEnrollmentInvites(){
    const data = await api("/api/account/enrollment-invites", {cache:"no-store"});
    const list = byId("pendingEnrollment"); list.replaceChildren();
    byId("addUzeboxButton").disabled = data.invites.length > 0;
    for(const invite of data.invites){
        const row = document.createElement("p");
        const description = document.createElement("span");
        description.textContent = `Enrollment ${invite.state === "enrolling" ? "in progress" : "code pending"} · Expires ${formatTime(invite.expires_at)}. Lost the code? Cancel it and create another. `;
        const cancel = document.createElement("button"); cancel.type="button"; cancel.className="btn";
        cancel.textContent="Cancel enrollment";
        cancel.addEventListener("click", async()=>{
            if(!confirm("Cancel this pending enrollment? Any console still enrolling with it will need a new code.")) return;
            cancel.disabled=true;
            try{
                await api("/api/account/enrollment-invites", {method:"DELETE", headers:{"content-type":"application/json","X-CSRF-Token":csrfToken}, body:JSON.stringify({id:invite.id})});
                byId("enrollmentCode").textContent=""; byId("enrollmentCodeBox").classList.add("hidden");
                await loadEnrollmentInvites(); byId("enrollmentMsg").textContent="Enrollment canceled.";
            }catch(error){byId("enrollmentMsg").textContent=error.message;cancel.disabled=false;}
        });
        row.append(description,cancel);list.append(row);
    }
}
byId("addUzeboxButton").addEventListener("click", async event=>{
    const button=event.currentTarget;button.disabled=true;
    byId("enrollmentMsg").textContent="Creating enrollment code…";
    try{
        const result=await api("/api/account/enrollment-invites", {method:"POST",headers:{"content-type":"application/json","X-CSRF-Token":csrfToken},body:"{}"});
        byId("enrollmentCode").textContent=result.invite_code;
        byId("enrollmentExpiry").textContent=`Expires ${formatTime(result.expires_at)} (24 hours).`;
        byId("enrollmentCodeBox").classList.remove("hidden");
        byId("enrollmentMsg").textContent="Code ready. Enter it on your Uzebox.";
        await loadEnrollmentInvites();
    }catch(error){byId("enrollmentMsg").textContent=error.message;button.disabled=false;}
});
byId("copyEnrollmentCode").addEventListener("click", async()=>{
    try{await navigator.clipboard.writeText(byId("enrollmentCode").textContent);byId("enrollmentMsg").textContent="Code copied.";}
    catch{byId("enrollmentMsg").textContent="Select the code and copy it manually.";}
});


// Refresh account status while the owner completes setup on the console.
let enrollmentRefreshBusy=false;
async function refreshEnrollmentStatus(){
    if(enrollmentRefreshBusy || document.hidden || !csrfToken || byId("accountView").classList.contains("hidden")) return;
    enrollmentRefreshBusy=true;
    try{
        await Promise.all([loadDevices(),loadEnrollmentInvites()]);
    }catch(error){
        if(error.status===401 || error.status===403) location.reload();
    }finally{enrollmentRefreshBusy=false;}
}
setInterval(refreshEnrollmentStatus,10000);
document.addEventListener("visibilitychange",()=>{if(!document.hidden) refreshEnrollmentStatus();});
