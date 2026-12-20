#if AI_TRAINER

#ifndef TRAIN_POP_SIZE
#define TRAIN_POP_SIZE 8U
#endif
#if TRAIN_POP_SIZE != 8U
#error The EEPROM population layout currently requires TRAIN_POP_SIZE=8.
#endif
#ifndef TRAIN_TRIAL_PIECES
#define TRAIN_TRIAL_PIECES 320U
#endif
/* Routine generations deliberately use only two workloads: clean stacking plus
 * one rotating pressure workload.  The heavier best-ever qualification keeps
 * all three useful workloads and multiple seeds. */
#define TRAIN_ROUTINE_SCENARIO_COUNT 2U
#define TRAIN_QUAL_SCENARIO_COUNT    3U
#ifndef TRAIN_EVAL_SEEDS
#define TRAIN_EVAL_SEEDS 1U
#endif
#ifndef TRAIN_DIRECT_SEEDS
#define TRAIN_DIRECT_SEEDS 2U
#endif
#ifndef TRAIN_ABSOLUTE_FLOOR_PERCENT
#define TRAIN_ABSOLUTE_FLOOR_PERCENT 90U
#endif
#ifndef TRAIN_BEST_CHECK_INTERVAL
#define TRAIN_BEST_CHECK_INTERVAL 8U
#endif

#define TRAIN_TOURNAMENT_SIZE 3U

/* Every genome is evaluated alone against identical deterministic workloads.
 * Steady pressure was removed: ramp already covers gentle periodic garbage,
 * while burst tests recovery from irregular multi-line attacks. */
#define TRAIN_SCENARIO_CLEAN   0U
#define TRAIN_SCENARIO_BURST   1U
#define TRAIN_SCENARIO_RAMP    2U

/* Population genomes live in raw EEPROM so an 8-member population does not
 * consume another ~1 KiB of the ATmega644's SRAM. Only two genomes are loaded
 * at once for matches; the child is built directly into one of those buffers. */
#define TRAIN_POP_BASE           0x0000U
#define TRAIN_POP_SLOT_BYTES     0x00B0U /* 176 bytes; 78-gene schema */
#define TRAIN_POP_GENE_OFFSET    8U
#define TRAIN_POP_CRC_OFFSET     (TRAIN_POP_GENE_OFFSET+(AIG_COUNT*2U))
#define TRAIN_STATE_BASE         0x0580U
#define TRAIN_STATE_CRC_OFFSET   24U
#define TRAIN_EE_SLOT_A          0x0600U
#define TRAIN_EE_SLOT_B          0x0700U
#define TRAIN_EE_VERSION         5U
#define TRAIN_EE_GENE_OFFSET     24U
#define TRAIN_EE_CRC_OFFSET      (TRAIN_EE_GENE_OFFSET+(AIG_COUNT*2U))
#define TRAIN_V4_EE_VERSION      4U
#define TRAIN_V4_GENE_COUNT      66U
#define TRAIN_V4_GENE_OFFSET     24U
#define TRAIN_V4_CRC_OFFSET      (TRAIN_V4_GENE_OFFSET+(TRAIN_V4_GENE_COUNT*2U))

#define TRAIN_MAGIC0 'M'
#define TRAIN_MAGIC1 'T'
#define TRAIN_MAGIC2 'G'
#define TRAIN_MAGIC3 'N'
#define TRAIN_POP_MAGIC2 'P'
#define TRAIN_POP_MAGIC3 'G'
#define TRAIN_STATE_MAGIC2 'P'
#define TRAIN_STATE_MAGIC3 'S'

/* Fixed L1 magnitudes of the three structural weight groups. Multiplying an
 * entire linear heuristic by a positive scalar cannot change move ordering,
 * so rescale these groups after crossover/mutation to evolve ratios rather
 * than wasting generations on equivalent global magnitudes. */
#define TRAIN_BUILD_STRUCT_SUM 1688U
#define TRAIN_BAL_STRUCT_SUM   2052U
#define TRAIN_SURV_STRUCT_SUM  2573U

struct TrainerFitness {
	unsigned char survivalTopouts;
	unsigned int survivalLocks;
	unsigned int survivalLines;
	unsigned int pressureLines;
	unsigned int attackSent;
	unsigned int attackCancelled;
	unsigned long survivalQuality;
};

static struct AiGenome trainerWorkA;
static struct AiGenome trainerWorkB;
const struct AiGenome *trainerFieldGenome[2];
static struct TrainerFitness trainerFitness[TRAIN_POP_SIZE];
static struct TrainerFitness trainerDirectA;
static struct TrainerFitness trainerDirectB;

static unsigned long trainerGeneration;
static unsigned long trainerReplacements;
static unsigned long trainerRng=0x6d2b79f5UL;
static unsigned char trainerBestSaveSlot=0;
static unsigned char trainerLastReplace=0xff;
static unsigned char trainerLastBestSource=0xff;
static unsigned char trainerLastParentA=0xff;
static unsigned char trainerLastParentB=0xff;
static unsigned char trainerLastMutationA=0xff;
static unsigned char trainerLastMutationB=0xff;
static unsigned int trainerGarbageRng;
unsigned int trainerPieceSeed=0xace1U;
static unsigned int trainerLocked;
static unsigned long trainerQuality;
static unsigned int trainerAttackSent;
static unsigned int trainerAttackCancelled;
static unsigned int trainerPressureLines;
static unsigned int trainerPressureSeed;
static unsigned char trainerScenario;

static const signed int trainerDefaults[AIG_COUNT] PROGMEM={
	1200,10,13,90,55,40,60,40,
	70,50,60,1400,12,15,120,75,
	55,80,65,90,60,80,1700,16,
	17,180,110,80,110,100,120,50,
	90,1200,300,500,800,500,150,400,
	300,150,500,150,280,150,220,1000,
	1200,700,800,1100,1700,1400,1400,500,
	1000,650,100,250,550,550,500,250,
	150,650,-700,-150,300,5000,150,800,
	1700,4300,1100,2100,3300,4800
};

static const signed int trainerMin[AIG_COUNT] PROGMEM={
	100,0,0,0,0,0,0,0,
	0,0,0,100,0,0,0,0,
	0,0,0,0,0,0,100,0,
	0,0,0,0,0,0,0,0,
	0,100,0,0,0,0,0,0,
	0,0,0,0,0,0,0,0,
	0,0,0,0,0,0,0,0,
	0,0,0,0,0,0,0,0,
	0,0,-3000,-3000,-1000,0,-1000,0,
	0,0,0,0,0,0
};
static const signed int trainerMax[AIG_COUNT] PROGMEM={
	4000,80,120,1000,600,600,400,400,
	300,300,300,4000,80,120,1000,600,
	600,400,400,300,300,300,5000,80,
	150,1200,800,800,400,400,300,300,
	300,6000,1200,3000,3000,2500,1500,2500,
	2500,1000,2500,1200,2500,1500,2000,3500,
	3500,3500,3500,3500,4000,3500,3500,2500,
	3000,2500,1500,2000,3000,2500,2500,2000,
	2000,3000,3000,3000,4000,9000,3000,5000,
	7000,9000,4000,6000,8000,10000
};
static const signed int trainerStep[AIG_COUNT] PROGMEM={
	50,1,1,10,5,5,2,5,
	5,5,5,50,1,1,10,5,
	5,2,5,5,5,5,50,1,
	1,10,5,5,2,5,5,5,
	5,100,25,50,50,50,25,50,
	50,25,50,25,50,25,25,50,
	50,50,50,50,50,50,50,50,
	50,50,25,25,50,25,25,25,
	25,50,50,50,50,100,50,50,
	100,100,50,100,100,100
};
/* v4 -> v5 best-ever migration map. Population/state are not migrated because
 * their slot layout changed, but an uploaded/long-running v4 best genome can
 * seed the new 78-gene population. The twelve new genes retain v5 defaults. */
static const unsigned char trainerV4ToV5[TRAIN_V4_GENE_COUNT] PROGMEM={
	AIG_BUILD_HOLES,
	AIG_BUILD_AGGREGATE,
	AIG_BUILD_BUMPINESS,
	AIG_BUILD_RANGE,
	AIG_BUILD_CLIFF,
	AIG_BUILD_TOWER,
	AIG_BUILD_MAXHEIGHT,
	AIG_BAL_HOLES,
	AIG_BAL_AGGREGATE,
	AIG_BAL_BUMPINESS,
	AIG_BAL_RANGE,
	AIG_BAL_CLIFF,
	AIG_BAL_TOWER,
	AIG_BAL_MAXHEIGHT,
	AIG_SURV_HOLES,
	AIG_SURV_AGGREGATE,
	AIG_SURV_BUMPINESS,
	AIG_SURV_RANGE,
	AIG_SURV_CLIFF,
	AIG_SURV_TOWER,
	AIG_SURV_MAXHEIGHT,
	AIG_DANGER,
	AIG_BUILD_WELL_DEPTH,
	AIG_BUILD_WELL3,
	AIG_BUILD_FUTURE_I,
	AIG_BUILD_EDGE,
	AIG_BUILD_CENTER_PENALTY,
	AIG_BUILD_MULTI_WELL,
	AIG_BUILD_NO_WELL,
	AIG_BAL_WELL_DEPTH,
	AIG_BAL_FUTURE_I,
	AIG_BAL_EDGE,
	AIG_BAL_MULTI_WELL,
	AIG_SURV_DEEP_WELL,
	AIG_SURV_MULTI_WELL,
	AIG_BUILD_OUTGOING,
	AIG_BAL_OUTGOING,
	AIG_SURV_OUTGOING,
	AIG_BUILD_CANCEL,
	AIG_BAL_CANCEL,
	AIG_SURV_CANCEL,
	AIG_BUILD_B2B,
	AIG_BAL_B2B,
	AIG_SURV_B2B,
	AIG_BUILD_BREAK_B2B,
	AIG_BAL_BREAK_B2B,
	AIG_BUILD_PENDING,
	AIG_BAL_PENDING,
	AIG_SURV_PENDING,
	AIG_TAIL_SAFE,
	AIG_TAIL_UNSAFE,
	AIG_HOLD_SAFE,
	AIG_BOTH_SAFE,
	AIG_BUILD_I_WELL,
	AIG_BUILD_CLEAR1,
	AIG_BUILD_CLEAR2,
	AIG_BUILD_CLEAR3,
	AIG_BUILD_CLEAR4,
	AIG_BAL_CLEAR1,
	AIG_BAL_CLEAR2,
	AIG_BAL_CLEAR3,
	AIG_BAL_CLEAR4,
	AIG_SURV_CLEAR1,
	AIG_SURV_CLEAR2,
	AIG_SURV_CLEAR3,
	AIG_SURV_CLEAR4
};


static unsigned long TrainerRand32(void){
	unsigned long x=trainerRng;
	if(!x) x=0x6d2b79f5UL;
	x^=x<<13;
	x^=x>>17;
	x^=x<<5;
	trainerRng=x;
	return x;
}

static unsigned int TrainerCrcByte(unsigned int crc,unsigned char v){
	unsigned char i;
	crc^=(unsigned int)v<<8;
	for(i=0;i<8;i++) crc=(crc&0x8000U)?(unsigned int)((crc<<1)^0x1021U):(unsigned int)(crc<<1);
	return crc;
}

static unsigned long TrainerReadU32(unsigned int base,unsigned int off){
	unsigned long v=0;
	unsigned char i;
	for(i=0;i<4;i++) v|=(unsigned long)ReadEeprom((unsigned int)(base+off+i))<<(8U*i);
	return v;
}

static void TrainerLoadDefaults(struct AiGenome *g){
	unsigned char i;
	for(i=0;i<AIG_COUNT;i++) g->w[i]=(signed int)pgm_read_word(&trainerDefaults[i]);
}

static void TrainerCopyGenome(struct AiGenome *dst,const struct AiGenome *src){
	unsigned char i;
	for(i=0;i<AIG_COUNT;i++) dst->w[i]=src->w[i];
}

static signed int TrainerClampGene(unsigned char gene,signed long value){
	signed int minv=(signed int)pgm_read_word(&trainerMin[gene]);
	signed int maxv=(signed int)pgm_read_word(&trainerMax[gene]);
	if(value<(signed long)minv) value=minv;
	if(value>(signed long)maxv) value=maxv;
	return (signed int)value;
}

static void TrainerNormalizeGroup(struct AiGenome *g,unsigned char start,unsigned char count,unsigned int target){
	unsigned char i,largest=start;
	unsigned long sum=0,newSum=0;
	signed int largestValue=-32767;
	for(i=0;i<count;i++){
		signed int v=g->w[(unsigned char)(start+i)];
		if(v<0) v=(signed int)-v;
		sum+=(unsigned int)v;
		if(v>largestValue){ largestValue=v; largest=(unsigned char)(start+i); }
	}
	if(!sum) return;
	for(i=0;i<count;i++){
		unsigned char gene=(unsigned char)(start+i);
		unsigned long v=(unsigned int)g->w[gene];
		signed int nv=(signed int)((v*(unsigned long)target+(sum>>1))/sum);
		g->w[gene]=TrainerClampGene(gene,nv);
		newSum+=(unsigned int)g->w[gene];
	}
	/* Absorb integer-rounding residue in the largest term when limits allow. */
	if(newSum!=target){
		signed long v=(signed long)g->w[largest]+(signed long)target-(signed long)newSum;
		g->w[largest]=TrainerClampGene(largest,v);
	}
}

static void TrainerNormalizeStructural(struct AiGenome *g){
	TrainerNormalizeGroup(g,AIG_BUILD_HOLES,11,TRAIN_BUILD_STRUCT_SUM);
	TrainerNormalizeGroup(g,AIG_BAL_HOLES,11,TRAIN_BAL_STRUCT_SUM);
	TrainerNormalizeGroup(g,AIG_SURV_HOLES,11,TRAIN_SURV_STRUCT_SUM);
}

static unsigned int TrainerPopBase(unsigned char index){
	return (unsigned int)(TRAIN_POP_BASE+(unsigned int)index*TRAIN_POP_SLOT_BYTES);
}

static unsigned char TrainerPopRecordByte(const struct AiGenome *g,unsigned char index,unsigned int off){
	unsigned int gi;
	if(off==0) return TRAIN_MAGIC0;
	if(off==1) return TRAIN_MAGIC1;
	if(off==2) return TRAIN_POP_MAGIC2;
	if(off==3) return TRAIN_POP_MAGIC3;
	if(off==4) return TRAIN_EE_VERSION;
	if(off==5) return AIG_COUNT;
	if(off==6) return index;
	if(off==7) return 0;
	if(off>=TRAIN_POP_GENE_OFFSET && off<TRAIN_POP_CRC_OFFSET){
		gi=(off-TRAIN_POP_GENE_OFFSET)>>1;
		if((off-TRAIN_POP_GENE_OFFSET)&1U) return (unsigned char)((unsigned int)g->w[gi]>>8);
		return (unsigned char)g->w[gi];
	}
	return 0xff;
}

static bool TrainerPopSlotValid(unsigned char index){
	unsigned int base=TrainerPopBase(index),off,crc=0xffffU,stored;
	if(ReadEeprom(base+0)!=TRAIN_MAGIC0 || ReadEeprom(base+1)!=TRAIN_MAGIC1 ||
	   ReadEeprom(base+2)!=TRAIN_POP_MAGIC2 || ReadEeprom(base+3)!=TRAIN_POP_MAGIC3) return false;
	if(ReadEeprom(base+4)!=TRAIN_EE_VERSION || ReadEeprom(base+5)!=AIG_COUNT || ReadEeprom(base+6)!=index) return false;
	for(off=0;off<TRAIN_POP_CRC_OFFSET;off++) crc=TrainerCrcByte(crc,ReadEeprom((unsigned int)(base+off)));
	stored=(unsigned int)ReadEeprom(base+TRAIN_POP_CRC_OFFSET) |
		((unsigned int)ReadEeprom(base+TRAIN_POP_CRC_OFFSET+1U)<<8);
	return crc==stored;
}

static void TrainerLoadPopulationGenome(unsigned char index,struct AiGenome *g){
	unsigned int base=TrainerPopBase(index),i,lo,hi;
	for(i=0;i<AIG_COUNT;i++){
		lo=ReadEeprom((unsigned int)(base+TRAIN_POP_GENE_OFFSET+i*2U));
		hi=ReadEeprom((unsigned int)(base+TRAIN_POP_GENE_OFFSET+i*2U+1U));
		g->w[i]=(signed int)(lo|(hi<<8));
	}
}

static signed int TrainerReadPopulationGene(unsigned char index,unsigned char gene){
	unsigned int base=(unsigned int)(TrainerPopBase(index)+TRAIN_POP_GENE_OFFSET+(unsigned int)gene*2U);
	unsigned int v=(unsigned int)ReadEeprom(base)|((unsigned int)ReadEeprom((unsigned int)(base+1U))<<8);
	return (signed int)v;
}

static void TrainerSavePopulationGenome(unsigned char index,const struct AiGenome *g){
	unsigned int base=TrainerPopBase(index),off,crc=0xffffU;
	WriteEeprom(base,0);
	for(off=4;off<TRAIN_POP_CRC_OFFSET;off++) WriteEeprom((unsigned int)(base+off),TrainerPopRecordByte(g,index,off));
	for(off=0;off<TRAIN_POP_CRC_OFFSET;off++) crc=TrainerCrcByte(crc,TrainerPopRecordByte(g,index,off));
	WriteEeprom((unsigned int)(base+TRAIN_POP_CRC_OFFSET),(unsigned char)crc);
	WriteEeprom((unsigned int)(base+TRAIN_POP_CRC_OFFSET+1U),(unsigned char)(crc>>8));
	WriteEeprom(base+1,TRAIN_MAGIC1);
	WriteEeprom(base+2,TRAIN_POP_MAGIC2);
	WriteEeprom(base+3,TRAIN_POP_MAGIC3);
	WriteEeprom(base+0,TRAIN_MAGIC0);
}

static unsigned char TrainerStateRecordByte(unsigned int off){
	if(off==0) return TRAIN_MAGIC0;
	if(off==1) return TRAIN_MAGIC1;
	if(off==2) return TRAIN_STATE_MAGIC2;
	if(off==3) return TRAIN_STATE_MAGIC3;
	if(off==4) return TRAIN_EE_VERSION;
	if(off==5) return TRAIN_POP_SIZE;
	if(off==6) return trainerLastReplace;
	if(off==7) return trainerLastBestSource;
	if(off>=8 && off<12) return (unsigned char)(trainerGeneration>>(8U*(off-8U)));
	if(off>=12 && off<16) return (unsigned char)(trainerReplacements>>(8U*(off-12U)));
	if(off>=16 && off<20) return (unsigned char)(trainerRng>>(8U*(off-16U)));
	if(off==20) return trainerLastParentA;
	if(off==21) return trainerLastParentB;
	if(off==22) return trainerLastMutationA;
	if(off==23) return trainerLastMutationB;
	return 0xff;
}

static bool TrainerStateValid(void){
	unsigned int off,crc=0xffffU,stored;
	if(ReadEeprom(TRAIN_STATE_BASE+0)!=TRAIN_MAGIC0 || ReadEeprom(TRAIN_STATE_BASE+1)!=TRAIN_MAGIC1 ||
	   ReadEeprom(TRAIN_STATE_BASE+2)!=TRAIN_STATE_MAGIC2 || ReadEeprom(TRAIN_STATE_BASE+3)!=TRAIN_STATE_MAGIC3) return false;
	if(ReadEeprom(TRAIN_STATE_BASE+4)!=TRAIN_EE_VERSION || ReadEeprom(TRAIN_STATE_BASE+5)!=TRAIN_POP_SIZE) return false;
	for(off=0;off<TRAIN_STATE_CRC_OFFSET;off++) crc=TrainerCrcByte(crc,ReadEeprom((unsigned int)(TRAIN_STATE_BASE+off)));
	stored=(unsigned int)ReadEeprom(TRAIN_STATE_BASE+TRAIN_STATE_CRC_OFFSET) |
		((unsigned int)ReadEeprom(TRAIN_STATE_BASE+TRAIN_STATE_CRC_OFFSET+1U)<<8);
	return crc==stored;
}

static void TrainerLoadState(void){
	trainerLastReplace=ReadEeprom(TRAIN_STATE_BASE+6);
	trainerLastBestSource=ReadEeprom(TRAIN_STATE_BASE+7);
	trainerGeneration=TrainerReadU32(TRAIN_STATE_BASE,8);
	trainerReplacements=TrainerReadU32(TRAIN_STATE_BASE,12);
	trainerRng=TrainerReadU32(TRAIN_STATE_BASE,16);
	trainerLastParentA=ReadEeprom(TRAIN_STATE_BASE+20);
	trainerLastParentB=ReadEeprom(TRAIN_STATE_BASE+21);
	trainerLastMutationA=ReadEeprom(TRAIN_STATE_BASE+22);
	trainerLastMutationB=ReadEeprom(TRAIN_STATE_BASE+23);
	if(!trainerRng) trainerRng=0x6d2b79f5UL;
}

static void TrainerSaveState(void){
	unsigned int off,crc=0xffffU;
	WriteEeprom(TRAIN_STATE_BASE,0);
	for(off=4;off<TRAIN_STATE_CRC_OFFSET;off++) WriteEeprom((unsigned int)(TRAIN_STATE_BASE+off),TrainerStateRecordByte(off));
	for(off=0;off<TRAIN_STATE_CRC_OFFSET;off++) crc=TrainerCrcByte(crc,TrainerStateRecordByte(off));
	WriteEeprom(TRAIN_STATE_BASE+TRAIN_STATE_CRC_OFFSET,(unsigned char)crc);
	WriteEeprom(TRAIN_STATE_BASE+TRAIN_STATE_CRC_OFFSET+1U,(unsigned char)(crc>>8));
	WriteEeprom(TRAIN_STATE_BASE+1,TRAIN_MAGIC1);
	WriteEeprom(TRAIN_STATE_BASE+2,TRAIN_STATE_MAGIC2);
	WriteEeprom(TRAIN_STATE_BASE+3,TRAIN_STATE_MAGIC3);
	WriteEeprom(TRAIN_STATE_BASE+0,TRAIN_MAGIC0);
}

static unsigned char TrainerBestRecordByte(const struct AiGenome *g,unsigned char source,unsigned int off){
	unsigned int gi;
	if(off==0) return TRAIN_MAGIC0;
	if(off==1) return TRAIN_MAGIC1;
	if(off==2) return TRAIN_MAGIC2;
	if(off==3) return TRAIN_MAGIC3;
	if(off==4) return TRAIN_EE_VERSION;
	if(off==5) return AIG_COUNT;
	if(off==6) return source;
	if(off==7) return 0;
	if(off>=8 && off<12) return (unsigned char)(trainerGeneration>>(8U*(off-8U)));
	if(off>=12 && off<16) return (unsigned char)(trainerReplacements>>(8U*(off-12U)));
	if(off>=16 && off<20) return (unsigned char)(trainerRng>>(8U*(off-16U)));
	if(off==20) return trainerLastParentA;
	if(off==21) return trainerLastParentB;
	if(off==22) return trainerLastMutationA;
	if(off==23) return trainerLastMutationB;
	if(off>=TRAIN_EE_GENE_OFFSET && off<TRAIN_EE_CRC_OFFSET){
		gi=(off-TRAIN_EE_GENE_OFFSET)>>1;
		if((off-TRAIN_EE_GENE_OFFSET)&1U) return (unsigned char)((unsigned int)g->w[gi]>>8);
		return (unsigned char)g->w[gi];
	}
	return 0xff;
}

static bool TrainerBestSlotValid(unsigned int base){
	unsigned int off,crc=0xffffU,stored;
	if(ReadEeprom(base+0)!=TRAIN_MAGIC0 || ReadEeprom(base+1)!=TRAIN_MAGIC1 ||
	   ReadEeprom(base+2)!=TRAIN_MAGIC2 || ReadEeprom(base+3)!=TRAIN_MAGIC3) return false;
	if(ReadEeprom(base+4)!=TRAIN_EE_VERSION || ReadEeprom(base+5)!=AIG_COUNT) return false;
	for(off=0;off<TRAIN_EE_CRC_OFFSET;off++) crc=TrainerCrcByte(crc,ReadEeprom((unsigned int)(base+off)));
	stored=(unsigned int)ReadEeprom(base+TRAIN_EE_CRC_OFFSET) |
		((unsigned int)ReadEeprom(base+TRAIN_EE_CRC_OFFSET+1U)<<8);
	return crc==stored;
}

static unsigned int TrainerNewestBestBase(void){
	bool a=TrainerBestSlotValid(TRAIN_EE_SLOT_A);
	bool b=TrainerBestSlotValid(TRAIN_EE_SLOT_B);
	if(a && b){
		unsigned long ga=TrainerReadU32(TRAIN_EE_SLOT_A,8),gb=TrainerReadU32(TRAIN_EE_SLOT_B,8);
		unsigned long ra=TrainerReadU32(TRAIN_EE_SLOT_A,12),rb=TrainerReadU32(TRAIN_EE_SLOT_B,12);
		if(gb>ga || (gb==ga && rb>ra)) return TRAIN_EE_SLOT_B;
		return TRAIN_EE_SLOT_A;
	}
	if(a) return TRAIN_EE_SLOT_A;
	if(b) return TRAIN_EE_SLOT_B;
	return 0;
}

static bool TrainerLoadBestGenome(struct AiGenome *g){
	unsigned int base=TrainerNewestBestBase(),i,lo,hi;
	if(!base) return false;
	for(i=0;i<AIG_COUNT;i++){
		lo=ReadEeprom((unsigned int)(base+TRAIN_EE_GENE_OFFSET+i*2U));
		hi=ReadEeprom((unsigned int)(base+TRAIN_EE_GENE_OFFSET+i*2U+1U));
		g->w[i]=(signed int)(lo|(hi<<8));
	}
	trainerBestSaveSlot=(base==TRAIN_EE_SLOT_A)?1U:0U;
	return true;
}

static bool TrainerV4BestSlotValid(unsigned int base){
	unsigned int off,crc=0xffffU,stored;
	if(ReadEeprom(base+0)!=TRAIN_MAGIC0 || ReadEeprom(base+1)!=TRAIN_MAGIC1 ||
	   ReadEeprom(base+2)!=TRAIN_MAGIC2 || ReadEeprom(base+3)!=TRAIN_MAGIC3) return false;
	if(ReadEeprom(base+4)!=TRAIN_V4_EE_VERSION || ReadEeprom(base+5)!=TRAIN_V4_GENE_COUNT) return false;
	for(off=0;off<TRAIN_V4_CRC_OFFSET;off++) crc=TrainerCrcByte(crc,ReadEeprom((unsigned int)(base+off)));
	stored=(unsigned int)ReadEeprom(base+TRAIN_V4_CRC_OFFSET) |
		((unsigned int)ReadEeprom(base+TRAIN_V4_CRC_OFFSET+1U)<<8);
	return crc==stored;
}

static bool TrainerLoadV4BestGenome(struct AiGenome *g){
	bool a=TrainerV4BestSlotValid(TRAIN_EE_SLOT_A);
	bool b=TrainerV4BestSlotValid(TRAIN_EE_SLOT_B);
	unsigned int base=0,i,lo,hi;
	if(a && b){
		unsigned long ga=TrainerReadU32(TRAIN_EE_SLOT_A,8),gb=TrainerReadU32(TRAIN_EE_SLOT_B,8);
		unsigned long ra=TrainerReadU32(TRAIN_EE_SLOT_A,12),rb=TrainerReadU32(TRAIN_EE_SLOT_B,12);
		base=(gb>ga || (gb==ga && rb>ra))?TRAIN_EE_SLOT_B:TRAIN_EE_SLOT_A;
	}else if(a) base=TRAIN_EE_SLOT_A;
	else if(b) base=TRAIN_EE_SLOT_B;
	if(!base) return false;

	TrainerLoadDefaults(g);
	for(i=0;i<TRAIN_V4_GENE_COUNT;i++){
		unsigned char gene=pgm_read_byte(&trainerV4ToV5[i]);
		lo=ReadEeprom((unsigned int)(base+TRAIN_V4_GENE_OFFSET+i*2U));
		hi=ReadEeprom((unsigned int)(base+TRAIN_V4_GENE_OFFSET+i*2U+1U));
		g->w[gene]=TrainerClampGene(gene,(signed int)(lo|(hi<<8)));
	}
	/* Preserve old evolution, but do not reintroduce the height-underweighting
	 * that prompted v5. New height/fit genes stay at v5 defaults, and these
	 * legacy terms get the stronger v5 floors before group normalization. */
	if(g->w[AIG_BUILD_AGGREGATE]<10) g->w[AIG_BUILD_AGGREGATE]=10;
	if(g->w[AIG_BUILD_MAXHEIGHT]<60) g->w[AIG_BUILD_MAXHEIGHT]=60;
	if(g->w[AIG_BAL_AGGREGATE]<12) g->w[AIG_BAL_AGGREGATE]=12;
	if(g->w[AIG_BAL_MAXHEIGHT]<80) g->w[AIG_BAL_MAXHEIGHT]=80;
	if(g->w[AIG_SURV_AGGREGATE]<16) g->w[AIG_SURV_AGGREGATE]=16;
	if(g->w[AIG_SURV_MAXHEIGHT]<110) g->w[AIG_SURV_MAXHEIGHT]=110;
	TrainerNormalizeStructural(g);
	return true;
}


static void TrainerSaveBest(const struct AiGenome *g,unsigned char source){
	unsigned int base=trainerBestSaveSlot?TRAIN_EE_SLOT_B:TRAIN_EE_SLOT_A;
	unsigned int off,crc=0xffffU;
	WriteEeprom(base,0);
	for(off=4;off<TRAIN_EE_CRC_OFFSET;off++) WriteEeprom((unsigned int)(base+off),TrainerBestRecordByte(g,source,off));
	for(off=0;off<TRAIN_EE_CRC_OFFSET;off++) crc=TrainerCrcByte(crc,TrainerBestRecordByte(g,source,off));
	WriteEeprom((unsigned int)(base+TRAIN_EE_CRC_OFFSET),(unsigned char)crc);
	WriteEeprom((unsigned int)(base+TRAIN_EE_CRC_OFFSET+1U),(unsigned char)(crc>>8));
	WriteEeprom(base+1,TRAIN_MAGIC1);
	WriteEeprom(base+2,TRAIN_MAGIC2);
	WriteEeprom(base+3,TRAIN_MAGIC3);
	WriteEeprom(base+0,TRAIN_MAGIC0);
	trainerBestSaveSlot^=1U;
	trainerLastBestSource=source;
}

static void TrainerMutateOne(struct AiGenome *g,unsigned char gene){
	signed int step,oldv,newv,delta;
	unsigned long r=TrainerRand32();
	step=(signed int)pgm_read_word(&trainerStep[gene]);
	step=(signed int)(step*(1U<<((r>>8)&3U)));
	if(step==0) step=1;
	delta=(r&0x80000000UL)?step:(signed int)-step;
	oldv=g->w[gene];
	newv=TrainerClampGene(gene,(signed long)oldv+delta);
	if(newv==oldv) newv=TrainerClampGene(gene,(signed long)oldv-delta);
	g->w[gene]=newv;
}

static void TrainerMutateGenome(struct AiGenome *g,unsigned char count,bool record){
	unsigned char a=(unsigned char)(TrainerRand32()%AIG_COUNT),b=0xff;
	TrainerMutateOne(g,a);
	if(count>1){
		do b=(unsigned char)(TrainerRand32()%AIG_COUNT); while(b==a);
		TrainerMutateOne(g,b);
	}
	TrainerNormalizeStructural(g);
	if(record){ trainerLastMutationA=a; trainerLastMutationB=b; }
}

static bool TrainerGenomeEqual(const struct AiGenome *a,const struct AiGenome *b){
	unsigned char i;
	for(i=0;i<AIG_COUNT;i++) if(a->w[i]!=b->w[i]) return false;
	return true;
}

static void TrainerInitializeStorage(void){
	unsigned char i;
	bool stateOk=TrainerStateValid();
	bool haveSeed;
	if(stateOk) TrainerLoadState();
	else{
		trainerGeneration=0;
		trainerReplacements=0;
		trainerRng=0x6d2b79f5UL;
		trainerLastReplace=trainerLastBestSource=0xff;
		trainerLastParentA=trainerLastParentB=0xff;
		trainerLastMutationA=trainerLastMutationB=0xff;
	}

	/* Prefer an existing v5 champion. If this is the first v5 run, import the
	 * user's CRC-valid v4 best-ever genome and retain the new surface-fit genes
	 * at their stronger v5 defaults. */
	haveSeed=TrainerLoadBestGenome(&trainerWorkB);
	if(!haveSeed) haveSeed=TrainerLoadV4BestGenome(&trainerWorkB);
	if(!haveSeed) TrainerLoadDefaults(&trainerWorkB);

	for(i=0;i<TRAIN_POP_SIZE;i++) if(!TrainerPopSlotValid(i)){
		TrainerCopyGenome(&trainerWorkA,&trainerWorkB);
		if(i){
			TrainerMutateGenome(&trainerWorkA,(unsigned char)(1U+(i%3U)),false);
		}
		TrainerSavePopulationGenome(i,&trainerWorkA);
	}

	if(!TrainerLoadBestGenome(&trainerWorkA)){
		TrainerLoadPopulationGenome(0,&trainerWorkA);
		TrainerSaveBest(&trainerWorkA,0);
	}
	TrainerSaveState();
}

unsigned int TrainerGarbageRandom(unsigned char field){
	unsigned int x=trainerGarbageRng;
	(void)field;
	if(!x) x=0x9e37U;
	x^=(unsigned int)(x<<7);
	x^=(unsigned int)(x>>9);
	x^=(unsigned int)(x<<8);
	trainerGarbageRng=x;
	return x;
}

/* The single-CPU trainer never sends its attack into field 1.  Attack is still
 * accounted so line clears that cancel incoming pressure or create outgoing
 * pressure remain useful fitness signals. */
bool TrainerSuppressGarbage(void){ return true; }

void TrainerRecordAttack(unsigned char field,unsigned char cancelled,unsigned char sent){
	unsigned int v;
	if(field!=0) return;
	v=(unsigned int)(trainerAttackCancelled+cancelled);
	trainerAttackCancelled=(v<trainerAttackCancelled)?65535U:v;
	v=(unsigned int)(trainerAttackSent+sent);
	trainerAttackSent=(v<trainerAttackSent)?65535U:v;
}

static unsigned int TrainerPressureHash(unsigned int piece){
	unsigned int x=(unsigned int)(trainerPressureSeed^(unsigned int)(piece*40503U)^
		(unsigned int)((unsigned int)trainerScenario*0x4f1dU));
	if(!x) x=0xa511U;
	x^=(unsigned int)(x<<7);
	x^=(unsigned int)(x>>9);
	x^=(unsigned int)(x<<8);
	return x;
}

/* Return the garbage burst queued after this lock.  The schedule depends only
 * on scenario, seed and lock number, so every genome is tested against the same
 * external pressure.  Garbage is queued now, giving the NEXT piece one chance
 * to cancel it with an attack before processGarbage() raises the stack. */
static unsigned char TrainerPressureForLock(unsigned int lockNo){
	unsigned int h;
	unsigned char interval;
	if(trainerScenario==TRAIN_SCENARIO_CLEAN || lockNo==0) return 0;

	h=TrainerPressureHash(lockNo);
	if(trainerScenario==TRAIN_SCENARIO_BURST){
		/* Irregular 2-3 line attacks, averaging roughly one burst per nine pieces. */
		if((h%9U)!=0U) return 0;
		return (unsigned char)(2U+((h>>8)&1U));
	}

	/* Ramping pressure: forgiving early stack-building, then increasingly
	 * frequent garbage so high-stack or hole-prone genomes eventually fail. */
	if(lockNo<80U){ interval=12U; }
	else if(lockNo<160U){ interval=9U; }
	else if(lockNo<240U){ interval=7U; }
	else { interval=5U; }
	if((lockNo%interval)!=0U) return 0;
	if(lockNo<160U) return 1U;
	if(lockNo<240U) return 2U;
	return (unsigned char)(2U+((h>>8)&1U));
}

static void TrainerQueueSyntheticGarbage(void){
	unsigned char add=TrainerPressureForLock(trainerLocked);
	unsigned char oldq,newq,accepted;
	if(!add || trainerLocked>=TRAIN_TRIAL_PIECES) return;
	oldq=fields[0].garbageQueue;
	/* Keep a burst survivable and bound time spent draining garbage between
	 * pieces. A genome that cannot cancel pressure can still accumulate 12 lines. */
	newq=(unsigned char)(oldq+add);
	if(newq<oldq || newq>12U) newq=12U;
	accepted=(unsigned char)(newq-oldq);
	fields[0].garbageQueue=newq;
	trainerPressureLines=(trainerPressureLines>65535U-accepted)?65535U:
		(unsigned int)(trainerPressureLines+accepted);
}

void TrainerRecordSettledBoard(void){
	unsigned char col,row,heights[FIELD_WIDTH];
	unsigned char holes=0,bump=0,maxh=0,agg=0;
	unsigned char maxWell=0,deepWells=0,wellCol=0xff,heightRange=0;
	unsigned int cliff=0,tower=0,bit;
	bool excludeWell;

	for(col=0;col<FIELD_WIDTH;col++){
		bool seen=false;
		unsigned char h=0;
		bit=(1U<<col);
		for(row=0;row<FIELD_HEIGHT;row++){
			if(fields[f].rowBits[row]&bit){
				if(!seen){ h=(unsigned char)(FIELD_HEIGHT-row); seen=true; }
			}else if(seen && holes<250) holes++;
		}
		heights[col]=h;
		agg=(unsigned char)(agg+h);
		if(h>maxh) maxh=h;
		if(col){
			char d=(char)h-(char)heights[(unsigned char)(col-1)];
			if(d<0) d=-d;
			bump=(unsigned char)(bump+(unsigned char)d);
		}
	}

	for(col=0;col<FIELD_WIDTH;col++){
		unsigned char h=heights[col];
		unsigned char left=(col==0)?FIELD_HEIGHT:heights[(unsigned char)(col-1)];
		unsigned char right=(col==(FIELD_WIDTH-1))?FIELD_HEIGHT:heights[(unsigned char)(col+1)];
		unsigned char side=(left<right)?left:right;
		if(side>h){
			unsigned char depth=(unsigned char)(side-h);
			if(depth>maxWell){ maxWell=depth; wellCol=col; }
			if(depth>=3) deepWells++;
		}
	}
	excludeWell=(holes==0 && wellCol!=0xff && deepWells<=1 &&
		(wellCol==0 || wellCol==(FIELD_WIDTH-1)) && maxWell>0);

	{
		unsigned char minH=FIELD_HEIGHT,maxH2=0,have=0;
		for(col=0;col<FIELD_WIDTH;col++){
			unsigned char h=heights[col];
			if(excludeWell && col==wellCol) continue;
			if(!have || h<minH) minH=h;
			if(!have || h>maxH2) maxH2=h;
			have=1;
			if(col && !(excludeWell && (col==wellCol || (unsigned char)(col-1)==wellCol))){
				char d=(char)h-(char)heights[(unsigned char)(col-1)];
				if(d<0) d=-d;
				if(d>2){
					unsigned char excess=(unsigned char)(d-2);
					cliff+=(unsigned int)excess*(unsigned int)excess;
				}
			}
		}
		heightRange=have?(unsigned char)(maxH2-minH):0;
	}

	for(col=0;col<FIELD_WIDTH;col++){
		unsigned char h=heights[col],ref=0;
		bool haveNeighbor=false;
		if(excludeWell && col==wellCol) continue;
		if(col>0 && !(excludeWell && (unsigned char)(col-1)==wellCol)){
			ref=heights[(unsigned char)(col-1)];
			haveNeighbor=true;
		}
		if(col<(FIELD_WIDTH-1) && !(excludeWell && (unsigned char)(col+1)==wellCol)){
			unsigned char rh=heights[(unsigned char)(col+1)];
			if(!haveNeighbor || rh>ref) ref=rh;
			haveNeighbor=true;
		}
		if(haveNeighbor && h>(unsigned char)(ref+2)){
			unsigned char excess=(unsigned char)(h-ref-2);
			tower+=(unsigned int)excess*(unsigned int)excess;
		}
	}

	{
		bool ignored=false;
		unsigned char sFit=cpuBestCleanFitCost(heights,0,false,&ignored);
		unsigned char zFit=cpuBestCleanFitCost(heights,6,false,&ignored);
		unsigned char snakeFit=(sFit>zFit)?sFit:zFit;
		trainerLocked++;
		trainerQuality+=(unsigned long)holes*200UL+
			(unsigned long)bump*20UL+(unsigned long)heightRange*80UL+
			(unsigned long)cliff*45UL+(unsigned long)tower*35UL+
			(unsigned long)maxh*80UL+(unsigned long)agg*4UL+
			(unsigned long)snakeFit*60UL;
	}
	/* Do not wait for top-out before the external fitness notices a tall stack.
	 * Above height 8, maximum height is quadratically expensive. */
	if(maxh>8){
		unsigned char excess=(unsigned char)(maxh-8);
		trainerQuality+=(unsigned long)excess*(unsigned long)excess*150UL;
	}
	TrainerQueueSyntheticGarbage();
}

static unsigned int TrainerEvalSeed(unsigned char kind,unsigned char seedNo){
	unsigned long x=trainerGeneration*0x9e3779b9UL+(unsigned long)kind*0x85ebca6bUL+
		(unsigned long)(seedNo+1U)*0xc2b2ae35UL;
	x^=x>>16; x*=0x7feb352dUL; x^=x>>15; x*=0x846ca68bUL; x^=x>>16;
	{
		unsigned int s=(unsigned int)(x^(x>>16));
		return s?s:1U;
	}
}

static void TrainerClearFitness(struct TrainerFitness *a){
	unsigned char i;
	for(i=0;i<(unsigned char)sizeof(*a);i++) ((unsigned char *)a)[i]=0;
}

static unsigned int TrainerSatAddU16(unsigned int a,unsigned int b){
	unsigned long v=(unsigned long)a+b;
	return (v>65535UL)?65535U:(unsigned int)v;
}

static unsigned long TrainerAverageQuality(const struct TrainerFitness *a){
	return a->survivalLocks?(a->survivalQuality/(unsigned long)a->survivalLocks):0xffffffffUL;
}

/* Positive => a is better. Survival under identical synthetic pressure is the
 * primary objective. Once both genomes finish the same workload, line output,
 * board cleanliness and attack/cancellation quality break ties. */
static signed char TrainerCompareFitness(const struct TrainerFitness *a,const struct TrainerFitness *b){
	unsigned long aq,bq;
	unsigned int aa,ba;
	if(a->survivalTopouts!=b->survivalTopouts) return (a->survivalTopouts<b->survivalTopouts)?1:-1;
	if(a->survivalLocks!=b->survivalLocks) return (a->survivalLocks>b->survivalLocks)?1:-1;
	if(a->pressureLines!=b->pressureLines) return (a->pressureLines>b->pressureLines)?1:-1;
	if(a->survivalLines!=b->survivalLines) return (a->survivalLines>b->survivalLines)?1:-1;
	aq=TrainerAverageQuality(a); bq=TrainerAverageQuality(b);
	if(aq!=bq) return (aq<bq)?1:-1;
	aa=TrainerSatAddU16(a->attackSent,a->attackCancelled);
	ba=TrainerSatAddU16(b->attackSent,b->attackCancelled);
	if(aa!=ba) return (aa>ba)?1:-1;
	return 0;
}

static bool TrainerCandidateBeats(const struct TrainerFitness *candidate,const struct TrainerFitness *incumbent){
	if(incumbent->survivalLocks &&
	   (unsigned long)candidate->survivalLocks*100UL <
	   (unsigned long)incumbent->survivalLocks*TRAIN_ABSOLUTE_FLOOR_PERCENT) return false;
	return TrainerCompareFitness(candidate,incumbent)>0;
}

static void TrainerPrepareTrial(unsigned int seed,const struct AiGenome *g,unsigned char scenario){
	trainerPieceSeed=seed?seed:0xace1U;
	trainerGarbageRng=(unsigned int)(seed^0x51a7U^((unsigned int)scenario*0x137bU));
	trainerPressureSeed=(unsigned int)(seed^0xa315U^((unsigned int)scenario*0x6d2bU));
	trainerLocked=0;
	trainerQuality=0;
	trainerAttackSent=0;
	trainerAttackCancelled=0;
	trainerPressureLines=0;
	trainerScenario=scenario;
	trainerFieldGenome[0]=g;
	trainerFieldGenome[1]=g;
	DrawMapRLE(0,0,map_main);
	initFields();
	fields[0].currentState=0;
	/* Trainer gravity is deliberately slow: the search is evaluated as a decision
	 * function, while live 60 Hz feasibility remains a property of the normal game. */
	fields[0].gravity=120;
	fields[0].currGravity=0;
	f=0; cpuResetSearch();
	cpuBeamOwner=-1;
}

static void TrainerRunTrialLoaded(unsigned int seed,const struct AiGenome *g,
	struct TrainerFitness *dst,unsigned char scenario)
{
	TrainerPrepareTrial(seed,g,scenario);
	while(!fields[0].gameOver && trainerLocked<TRAIN_TRIAL_PIECES){
		/* No WaitVsync(): trainer time is simulated time. The video ISR may continue
		 * normally, but search/state transitions run as fast as spare AVR cycles allow. */
		cpuFrameToken=GetVsyncCounter();
		f=0;
		runStateMachine();
	}
	if(fields[0].gameOver && trainerLocked<TRAIN_TRIAL_PIECES) dst->survivalTopouts++;
	dst->survivalLocks=TrainerSatAddU16(dst->survivalLocks,trainerLocked);
	dst->survivalLines=TrainerSatAddU16(dst->survivalLines,fields[0].lines);
	dst->pressureLines=TrainerSatAddU16(dst->pressureLines,trainerPressureLines);
	dst->attackSent=TrainerSatAddU16(dst->attackSent,trainerAttackSent);
	dst->attackCancelled=TrainerSatAddU16(dst->attackCancelled,trainerAttackCancelled);
	dst->survivalQuality+=trainerQuality;
}

/* Routine evolution keeps clean stacking every generation and alternates the
 * pressure half between burst and ramp.  This cuts routine work in half while
 * ensuring both defensive workloads continue to influence selection. */
static unsigned char TrainerRoutineScenario(unsigned char slot){
	if(slot==0) return TRAIN_SCENARIO_CLEAN;
	return (trainerGeneration&1UL)?TRAIN_SCENARIO_BURST:TRAIN_SCENARIO_RAMP;
}

static unsigned char TrainerQualificationScenario(unsigned char slot){
	if(slot==0) return TRAIN_SCENARIO_CLEAN;
	if(slot==1) return TRAIN_SCENARIO_BURST;
	return TRAIN_SCENARIO_RAMP;
}

static void TrainerEvaluateRoutineGenome(const struct AiGenome *g,struct TrainerFitness *dst){
	unsigned char scenarioSlot,scenario,seedNo;
	unsigned int seed;
	TrainerClearFitness(dst);
	for(seedNo=0;seedNo<TRAIN_EVAL_SEEDS;seedNo++){
		for(scenarioSlot=0;scenarioSlot<TRAIN_ROUTINE_SCENARIO_COUNT;scenarioSlot++){
			scenario=TrainerRoutineScenario(scenarioSlot);
			seed=TrainerEvalSeed((unsigned char)(0x10U+scenario),seedNo);
			TrainerRunTrialLoaded(seed,g,dst,scenario);
		}
	}
}

static void TrainerEvaluatePopulation(void){
	unsigned char i,scenarioSlot,scenario,seedNo;
	unsigned int seed;
	for(i=0;i<TRAIN_POP_SIZE;i++) TrainerClearFitness(&trainerFitness[i]);

	/* Every population member receives the same routine suite. Clean stacking is
	 * always present; burst and ramp alternate by generation. */
	for(seedNo=0;seedNo<TRAIN_EVAL_SEEDS;seedNo++){
		for(scenarioSlot=0;scenarioSlot<TRAIN_ROUTINE_SCENARIO_COUNT;scenarioSlot++){
			scenario=TrainerRoutineScenario(scenarioSlot);
			seed=TrainerEvalSeed((unsigned char)(0x10U+scenario),seedNo);
			for(i=0;i<TRAIN_POP_SIZE;i++){
				TrainerLoadPopulationGenome(i,&trainerWorkA);
				TrainerRunTrialLoaded(seed,&trainerWorkA,&trainerFitness[i],scenario);
			}
		}
	}
}

static unsigned char TrainerBestPopulationIndex(void){
	unsigned char i,best=0;
	for(i=1;i<TRAIN_POP_SIZE;i++) if(TrainerCompareFitness(&trainerFitness[i],&trainerFitness[best])>0) best=i;
	return best;
}

static unsigned char TrainerWorstPopulationIndex(void){
	unsigned char i,worst=0;
	for(i=1;i<TRAIN_POP_SIZE;i++) if(TrainerCompareFitness(&trainerFitness[i],&trainerFitness[worst])<0) worst=i;
	return worst;
}

static unsigned char TrainerTournamentPick(unsigned char avoid){
	unsigned char n,candidate,best=0xff;
	for(n=0;n<TRAIN_TOURNAMENT_SIZE;n++){
		do candidate=(unsigned char)(TrainerRand32()%TRAIN_POP_SIZE); while(candidate==avoid);
		if(best==0xff || TrainerCompareFitness(&trainerFitness[candidate],&trainerFitness[best])>0) best=candidate;
	}
	return best;
}

static void TrainerMakeChild(unsigned char parentA,unsigned char parentB){
	unsigned char i,mutations;
	trainerLastParentA=parentA;
	trainerLastParentB=parentB;
	for(i=0;i<AIG_COUNT;i++){
		signed int a=TrainerReadPopulationGene(parentA,i);
		signed int b=TrainerReadPopulationGene(parentB,i);
		unsigned long r=TrainerRand32();
		/* Mostly uniform crossover, with occasional midpoint blending to bridge
		 * useful ratios that neither parent contains exactly. */
		if((r&7U)==0) trainerWorkA.w[i]=(signed int)(((signed long)a+(signed long)b)/2L);
		else trainerWorkA.w[i]=(r&8U)?a:b;
	}
	mutations=(TrainerRand32()&3U)?1U:2U; /* 75% one gene, 25% two genes */
	TrainerMutateGenome(&trainerWorkA,mutations,true);
}

static void TrainerRunDirectSuite(struct TrainerFitness *a,struct TrainerFitness *b){
	unsigned char seedNo,scenarioSlot,scenario;
	unsigned int seed;
	TrainerClearFitness(a); TrainerClearFitness(b);
	for(seedNo=0;seedNo<TRAIN_DIRECT_SEEDS;seedNo++){
		for(scenarioSlot=0;scenarioSlot<TRAIN_QUAL_SCENARIO_COUNT;scenarioSlot++){
			scenario=TrainerQualificationScenario(scenarioSlot);
			seed=TrainerEvalSeed((unsigned char)(0x30U+scenario),seedNo);
			/* Best-ever promotion is intentionally expensive: candidate and incumbent
			 * receive identical clean, burst and ramp workloads across multiple seeds. */
			TrainerRunTrialLoaded(seed,&trainerWorkA,a,scenario);
			TrainerRunTrialLoaded(seed,&trainerWorkB,b,scenario);
		}
	}
}

static bool TrainerChallengeBest(unsigned char source){
	if(!TrainerLoadBestGenome(&trainerWorkB)){
		TrainerSaveBest(&trainerWorkA,source);
		return true;
	}
	if(TrainerGenomeEqual(&trainerWorkA,&trainerWorkB)) return false;
	TrainerRunDirectSuite(&trainerDirectA,&trainerDirectB);
	if(TrainerCandidateBeats(&trainerDirectA,&trainerDirectB)){
		TrainerSaveBest(&trainerWorkA,source);
		return true;
	}
	return false;
}

static void TrainerDrawSummary(unsigned char leader,unsigned char weakest,unsigned char replaced,bool bestSaved){
	ClearVram();
	Print(7,3,PSTR("MEGATRIS POP TRAINER"));
	Print(7,6,PSTR("GEN")); PrintUnsignedRight(25,6,trainerGeneration);
	Print(7,8,PSTR("REPLACED")); PrintUnsignedRight(25,8,trainerReplacements);
	Print(7,10,PSTR("LEADER")); PrintUnsignedRight(25,10,leader);
	Print(7,11,PSTR("WEAKEST")); PrintUnsignedRight(25,11,weakest);
	Print(7,13,PSTR("PARENTS")); PrintUnsignedRight(21,13,trainerLastParentA); PrintChar(22,13,'/'); PrintUnsignedRight(25,13,trainerLastParentB);
	Print(7,15,PSTR("MUT")); PrintUnsignedRight(21,15,trainerLastMutationA);
	if(trainerLastMutationB!=0xff){ PrintChar(22,15,'/'); PrintUnsignedRight(25,15,trainerLastMutationB); }
	if(replaced!=0xff){ Print(7,17,PSTR("CHILD REPLACED")); PrintUnsignedRight(25,17,replaced); }
	else Print(7,17,PSTR("CHILD REJECTED"));
	Print(7,19,bestSaved?PSTR("NEW BEST SAVED"):PSTR("BEST UNCHANGED"));
}

void TrainerMain(void){
	unsigned char leader,weakest,parentA,parentB,replaced;
	bool bestSaved;

	SetFontTable(fonts);
	SetTileTable((const char *)tetrisTiles);
	fields[0].useGhostBlock=false;
	fields[1].useGhostBlock=false;
	fields[0].dasDelay=fields[1].dasDelay=DAS_DEFAULT;
	fields[0].aprDelay=fields[1].aprDelay=APR_DEFAULT;
	/* Keep VS attack/cancel rules enabled, but only field 0 is ever serviced.
	 * Field 1 is an inert sink and outgoing garbage is suppressed by the trainer. */
	vsMode=true;
	cpuMode=true;
	demoMode=true;
	cpuSkill=CPU_SKILL_MAX;
	P1Level=P2Level=CPU_VS_CPU_LEVEL;
	TrainerInitializeStorage();

	while(1){
		trainerGeneration++;
		TrainerEvaluatePopulation();
		leader=TrainerBestPopulationIndex();
		weakest=TrainerWorstPopulationIndex();
		bestSaved=false;

		/* Best-ever promotion is deliberately decoupled from routine replacement.
		 * Only the periodic population leader pays for the heavier multi-seed suite.
		 * Generation 1 still captures a strong diversified initial member. */
		if(trainerGeneration==1UL
#if TRAIN_BEST_CHECK_INTERVAL > 0
		   || (trainerGeneration%TRAIN_BEST_CHECK_INTERVAL)==0
#endif
		){
			TrainerLoadPopulationGenome(leader,&trainerWorkA);
			if(TrainerChallengeBest(leader)) bestSaved=true;
		}

		parentA=TrainerTournamentPick(0xff);
		parentB=TrainerTournamentPick(parentA);
		TrainerMakeChild(parentA,parentB);
		/* The weakest member was already measured on this generation's exact
		 * routine workload. Evaluate only the child on that same suite and compare
		 * against the cached result instead of rerunning both genomes. */
		TrainerEvaluateRoutineGenome(&trainerWorkA,&trainerDirectA);
		replaced=0xff;
		if(TrainerCandidateBeats(&trainerDirectA,&trainerFitness[weakest])){
			TrainerSavePopulationGenome(weakest,&trainerWorkA);
			trainerReplacements++;
			trainerLastReplace=weakest;
			replaced=weakest;
		}
		TrainerSaveState();
		TrainerDrawSummary(leader,weakest,replaced,bestSaved);
		/* No delay: start the next population evaluation immediately. */
	}
}

#endif
