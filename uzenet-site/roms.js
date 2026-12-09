const byId = id => document.getElementById(id);
let csrfToken = "";

async function api(path, options={}){
	const response = await fetch(path, {credentials:"include", cache:"no-store", ...options});
	const result = await response.json().catch(() => ({}));
	if(!response.ok) throw Object.assign(new Error(result.error || `HTTP ${response.status}`), {status:response.status});
	return result;
}

function formatTime(value){ return value ? new Date(value * 1000).toLocaleString() : "Unknown"; }
function formatBytes(value){
	const bytes = Number(value) || 0;
	if(bytes < 1024) return `${bytes} B`;
	if(bytes < 1024 * 1024) return `${(bytes / 1024).toFixed(1)} KiB`;
	return `${(bytes / (1024 * 1024)).toFixed(2)} MiB`;
}

function renderRoms(roms){
	const list = byId("romList"); list.replaceChildren();
	for(const rom of roms){
		const row = document.createElement("section"); row.className = "romRow";
		const info = document.createElement("div");
		const title = document.createElement("strong"); title.textContent = rom.title;
		const room = document.createElement("div"); room.className = "romRoomId"; room.textContent = `Room ID ${rom.room_rom_id}`;
		const meta = document.createElement("div"); meta.className = "hint";
		meta.textContent = `Build ${rom.build} · ${rom.version || "Unversioned"} · ${rom.file_name} · ${formatBytes(rom.file_size)} · ${rom.updater_compatible ? "Updater ready" : "Web only"} · Updated ${formatTime(rom.updated_at)}`;
		const hash = document.createElement("div"); hash.className = "hint"; hash.textContent = `SHA-256 ${rom.sha256}`;
		info.append(title, room, meta, hash);
		if(rom.description){ const desc=document.createElement("p"); desc.className="small"; desc.textContent=rom.description; info.appendChild(desc); }
		if(rom.release_notes){ const notes=document.createElement("p"); notes.className="small"; notes.textContent=`Release notes: ${rom.release_notes}`; info.appendChild(notes); }
		const download = document.createElement("a"); download.className = "btn"; download.href = rom.download_url; download.textContent = "Download";
		row.append(info, download); list.appendChild(row);
	}
	if(!roms.length){ const empty=document.createElement("p"); empty.className="small"; empty.textContent="No official ROMs are published yet."; list.appendChild(empty); }
}

async function initialize(){
	try{
		const me = await api("/api/me").catch(error => { if(error.status === 401) return null; throw error; });
		if(me){
			csrfToken = me.csrf_token;
			if(me.is_admin) byId("navAdmin").classList.remove("hidden");
			byId("logoutButton").classList.remove("hidden");
		}
		const data = await api("/api/roms");
		renderRoms(data.roms || []);
		byId("loadingCard").classList.add("hidden"); byId("romView").classList.remove("hidden");
	}catch(error){
		byId("loadingCard").classList.add("hidden"); byId("deniedCard").classList.remove("hidden"); byId("deniedText").textContent = error.message;
	}
}

byId("logoutButton").addEventListener("click", async () => {
	await api("/api/logout", {method:"POST", headers:{"X-CSRF-Token":csrfToken}}); location.href = "/";
});
initialize();
