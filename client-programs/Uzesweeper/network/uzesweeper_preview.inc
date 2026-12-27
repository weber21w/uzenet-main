/* Presentation-only prediction: one reveal bit per cell plus at most nine
 * sparse mark overrides (eight queued actions and one in flight). No second
 * minefield/viewfield or rollback snapshot is allocated. */
static struct {
	uint8_t revealed[(MAXWIDTH*MAXHEIGHT+7u)/8u];
	struct {uint16_t cell;uint8_t value;} marks[NET_QUEUE+1u];
	uint8_t markCount;
	int8_t flagDelta;
	bool active,generated,lost;
	uint8_t applied;
	bool boundary;
} preview;

static bool PreviewRevealed(uint8_t x,uint8_t y){
	uint16_t bit=(uint16_t)y*MAXWIDTH+x;
	return (preview.revealed[bit>>3] & (1u<<(bit&7u)))!=0;
}

static uint8_t PreviewVisible(uint8_t x,uint8_t y){
	if(PreviewRevealed(x,y)){
		uint8_t value=GetGrid(x,y);
		return value==MINE?MINERED:value;
	}
	uint16_t cell=((uint16_t)y<<5)|x;
	for(uint8_t i=0;i<preview.markCount;i++)
		if(preview.marks[i].cell==cell) return preview.marks[i].value;
	return GetViewGrid(x,y);
}

static int NetworkPreviewFlagCount(void){return (int)numflags+preview.flagDelta;}
static bool NetworkPreviewHasLoss(void){return preview.lost;}
static void NetworkPreviewReset(void){memset(&preview,0,sizeof(preview));}

static void PreviewMark(uint8_t x,uint8_t y,uint8_t target){
 uint8_t old=PreviewVisible(x,y),value=target==0?FLAG:target==1?QUESTION:OPEN;
 if(old!=OPEN && old!=FLAG && old!=QUESTION) return;
	uint16_t cell=((uint16_t)y<<5)|x;
	uint8_t i;
	for(i=0;i<preview.markCount;i++) if(preview.marks[i].cell==cell) break;
	if(i==preview.markCount){
		if(i==NET_QUEUE+1u) return;
		preview.markCount++;
	}
	preview.marks[i].cell=cell;preview.marks[i].value=value;
	preview.flagDelta+=(value==FLAG)-(old==FLAG);
	preview.active=true;PaintGrid(x,y,value);
}

static bool PreviewRevealOne(uint8_t x,uint8_t y,bool question){
	uint8_t visible=PreviewVisible(x,y);
	if(visible!=OPEN && !(question && visible==QUESTION)) return false;
	uint16_t bit=(uint16_t)y*MAXWIDTH+x;
	preview.revealed[bit>>3] |= 1u<<(bit&7u);
	uint8_t value=GetGrid(x,y);
	preview.active=true;
	if(value==MINE) preview.lost=true;
	PaintGrid(x,y,value==MINE?MINERED:value);
	return true;
}

static void PreviewFlood(uint8_t x,uint8_t y,bool question){
	if(!PreviewRevealOne(x,y,question) || GetGrid(x,y)!=1u) return;
	uint8_t head=1,tail=0,count=1;
	bool overflow=false;
	scratch.search[0]=((uint16_t)y<<5)|x;
	while(count){
		uint16_t cell=scratch.search[tail];
		if(++tail==FLOOD_SEARCH_CAPACITY) tail=0;
		count--;
		uint8_t cx=cell&31u,cy=cell>>5;
		for(int8_t dy=-1;dy<=1;dy++)
		for(int8_t dx=-1;dx<=1;dx++){
			int8_t nx=cx+dx,ny=cy+dy;
			if(nx<0 || ny<0 || nx>=fwidth || ny>=fheight) continue;
			if(!PreviewRevealOne(nx,ny,false) || GetGrid(nx,ny)!=1u) continue;
			if(count<FLOOD_SEARCH_CAPACITY){
				scratch.search[head]=((uint16_t)ny<<5)|(uint8_t)nx;
				if(++head==FLOOD_SEARCH_CAPACITY) head=0;
				count++;
			}else overflow=true;
		}
		NetworkPoll();
	}
	/* If a frontier exceeded the bounded queue, repeatedly expand only zeros
	 * introduced by this preview. The reveal bits prevent duplicate work;
	 * existing canonical zeros cannot reopen an unrelated unmarked flag. */
	while(overflow){
		overflow=false;
		for(uint8_t cy=0;cy<fheight;cy++){
			for(uint8_t cx=0;cx<fwidth;cx++){
				if(!PreviewRevealed(cx,cy) || GetGrid(cx,cy)!=1u) continue;
				for(int8_t dy=-1;dy<=1;dy++)
				for(int8_t dx=-1;dx<=1;dx++){
					int8_t nx=cx+dx,ny=cy+dy;
					if(nx>=0 && ny>=0 && nx<fwidth && ny<fheight && PreviewRevealOne(nx,ny,false)) overflow=true;
				}
				NetworkPoll();
			}
		}
	}
}

static void PreviewChord(uint8_t x,uint8_t y){
	uint8_t value=PreviewVisible(x,y);
	if(value<2u || value>9u) return;
	uint8_t marked=0;
	for(int8_t dy=-1;dy<=1;dy++)
	for(int8_t dx=-1;dx<=1;dx++){
		int8_t nx=x+dx,ny=y+dy;
		if((dx || dy) && nx>=0 && ny>=0 && nx<fwidth && ny<fheight && PreviewVisible(nx,ny)==FLAG) marked++;
	}
	if(marked!=value-1u) return;
	for(int8_t dy=-1;dy<=1 && !preview.lost;dy++)
	for(int8_t dx=-1;dx<=1 && !preview.lost;dx++){
		int8_t nx=x+dx,ny=y+dy;
		if(!(dx || dy) || nx<0 || ny<0 || nx>=fwidth || ny>=fheight) continue;
		PreviewFlood(nx,ny,true);
	}
}

static void PreviewCommand(uint16_t command){
	uint8_t action=(command>>10)&7u,x=command&31u,y=(command>>5)&31u;
	if(!(command&NET_VALID) || x>=fwidth || y>=fheight || preview.lost) return;
	if(action==NET_MARK){PreviewMark(x,y,(command>>13)&3u);return;}
	if(action!=NET_REVEAL && action!=NET_CHORD) return;
	uint8_t visible=PreviewVisible(x,y);
	if(visible>=2u && visible<=9u){PreviewChord(x,y);return;}
	if(action==NET_CHORD || visible!=OPEN) return;
	if(!(flags&STARTED) && !preview.generated){
		/* The agreed board does not exist until its first reveal. Generate
		 * this provisional opening, retaining the original PRNG state so a
		 * different canonical first click regenerates from the shared seed. */
		/* Every provisional first opening guarantees a zero at its root.
		 * Paint that known result before spending CPU on mine generation. */
		PaintGrid(x,y,1u);
		uint32_t random=boardRandom;
		InitField(x,y);
		openingCandidate.seed=random;openingCandidate.after=boardRandom;
		openingCandidate.cell=((uint16_t)y<<5)|x;
		openingCandidate.width=fwidth;openingCandidate.height=fheight;
		openingCandidate.mines=nummines;openingCandidate.valid=true;
		boardRandom=random;preview.generated=true;
	}
	PreviewFlood(x,y,false);
}

static void NetworkPreviewUpdate(void){
	if(net.previewBusy || net.applying) return;
	net.previewBusy=true;net.previewDirty=false;
	bool playing=net.playing || coop.recovering || (net.handoff && net.lobbyPlaying);
	if(!playing || (net.failed && !coop.recovering) || net.quit) openingCandidate.valid=false;
	bool rebase=net.previewRebase || !playing || (net.failed && !coop.recovering) || net.quit || (flags&(LOST|WON));
	net.previewRebase=false;
	/* Restore only cells touched by the previous presentation, using the
	 * latest canonical state. No old logical state is ever copied back. */
	if(rebase && preview.active){
		for(uint8_t y=0;y<fheight;y++){
			for(uint8_t x=0;x<fwidth;x++)
				if(PreviewRevealed(x,y)) PaintGrid(x,y,GetViewGrid(x,y));
			NetworkPoll();
		}
		for(uint8_t i=0;i<preview.markCount;i++){
			uint16_t cell=preview.marks[i].cell;
			PaintGrid(cell&31u,cell>>5,GetViewGrid(cell&31u,cell>>5));
		}
	}
	if(rebase) NetworkPreviewReset();
	if(playing && !(net.failed && !coop.recovering) && !net.quit && !(flags&(LOST|WON))){
		/* Appended input can extend the existing preview immediately. Only a
		 * canonical grant requires clearing/replaying the pending sequence. */
		bool submitted=coop.pendingId && coop.pendingId!=coop.shared.ack[coop.origin];
		uint8_t count=net.count+(submitted?1u:0u);
		while(preview.applied<count && !preview.boundary){
			uint8_t i=preview.applied++;
			uint16_t command=submitted && !i ? coop.pending : net.queue[(net.read+i-(submitted?1u:0u))%NET_QUEUE];
			uint8_t action=(command>>10)&7u;
			if(action==NET_NEW || action==NET_QUIT){preview.boundary=true;break;}
			PreviewCommand(command);
		}
	}
	DrawMineCount();DrawFace(14u*8u,2u*8u,255u);
	net.previewBusy=false;
}
