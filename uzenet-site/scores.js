const byId=id=>document.getElementById(id);
const esc=s=>(""+s).replace(/[&<>"']/g,c=>({"&":"&amp;","<":"&lt;",">":"&gt;",'"':"&quot;","'":"&#039;"}[c]));
async function api(path){ const r=await fetch(path,{cache:"no-store",credentials:"include"}); if(!r.ok) throw new Error(`HTTP ${r.status}`); return r.json(); }
function scoreText(value,unit){
	value=Number(value); unit=String(unit||"");
	if(unit.toLowerCase()==="ms"){
		const minutes=Math.floor(value/60000), seconds=Math.floor((value%60000)/1000), ms=value%1000;
		return minutes ? `${minutes}:${String(seconds).padStart(2,"0")}.${String(ms).padStart(3,"0")}` : `${seconds}.${String(ms).padStart(3,"0")}s`;
	}
	return unit ? `${value} ${unit}` : String(value);
}
function renderHighScores(boards){
	const list=byId('highscoreBoards'); list.replaceChildren();
	if(!boards.length){ list.innerHTML='<p class="small">No high scores submitted yet.</p>'; return; }
	for(const board of boards){
		const section=document.createElement('section'); section.className='adminRom';
		const title=document.createElement('h2'); title.textContent=`${board.game_name} — ${board.name}`;
		const meta=document.createElement('div'); meta.className='hint'; meta.textContent=`${board.room_rom_id} · Board ${board.board_id} · ${board.sort_order==='low'?'Lower':'Higher'} is better · ${board.players} players · ${board.submissions} distinct submissions${board.enabled?'':' · DISABLED'}`;
		section.append(title,meta);
		const table=document.createElement('table'); table.className='opsTable'; table.innerHTML='<thead><tr><th>#</th><th>Player</th><th>Score</th></tr></thead>';
		const body=document.createElement('tbody');
		(board.top||[]).forEach(r=>{ const tr=document.createElement('tr'); tr.innerHTML=`<td>${r.rank}</td><td>${esc(r.name)}</td><td><strong>${esc(scoreText(r.score,board.unit))}</strong></td>`; body.appendChild(tr); });
		table.appendChild(body); section.appendChild(table); list.appendChild(section);
	}
}
async function renderElo(data){
	const list=byId('eloBoards'); list.replaceChildren();
	const games=data.elo_games||data.games||[];
	if(!games.length){ list.innerHTML='<p class="small">No rated matches yet.</p>'; return; }
	for(const summary of games){
		const full=await api(`/api/elo/${encodeURIComponent(summary.room_rom_id)}`); const game=full.game;
		const section=document.createElement('section'); section.className='adminRom';
		const title=document.createElement('h2'); title.textContent=game.name;
		const meta=document.createElement('div'); meta.className='hint'; meta.textContent=`${game.room_rom_id} · Start ${game.initial_rating} · K=${game.k_factor} · ${game.players} players · ${game.matches} matches${game.enabled?'':' · RATING DISABLED'}`;
		section.append(title,meta);
		const table=document.createElement('table'); table.className='opsTable'; table.innerHTML='<thead><tr><th>#</th><th>Player</th><th>Elo</th><th>Peak</th><th>Games</th><th>W-L-D</th></tr></thead>';
		const body=document.createElement('tbody');
		(game.ratings||[]).forEach((r,i)=>{ const tr=document.createElement('tr'); tr.innerHTML=`<td>${i+1}</td><td>${esc(r.name)}</td><td><strong>${r.rating}</strong></td><td>${r.peak_rating}</td><td>${r.games}</td><td>${r.wins}-${r.losses}-${r.draws}</td>`; body.appendChild(tr); });
		table.appendChild(body); section.appendChild(table); list.appendChild(section);
	}
}
async function load(){
	try{
		const data=await api('/api/scores'); byId('scoresUpdated').textContent=`Updated: ${data.updated_at}`;
		renderHighScores(data.highscore_boards||[]); await renderElo(data);
	}catch(error){ byId('scoresUpdated').textContent=`Unable to load scores: ${error.message}`; }
}
load();
