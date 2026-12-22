/* Run unchanged inputs against both flat/MARIA and compact/native builds.
 * Hash every live gameplay interval and the final semantic view each frame. */
#include "joust7800_game.h"
#include "joust7800_ram.h"
#include "joust7800_ram_layout.h"
#include "original_ram_regions.h"
#include "joust7800_platform.h"
#include "joust7800_view.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static u8 tiles[24][20];
static JoustViewSprite commands[64];
static u8 count;
static u32 hash;

static u8 canonical_value(u16 a,u8 v){
 if((u16)(a-0xf3u)<10 || (u16)(a-0x2272u)<25 || (u16)(a-0x14au)<10)return v&1;
 if((u16)(a-0x233au)<25 || (u16)(a-0x202eu)<10)return v&1?(v&128?255:1):0;
 return v;
}
static void hash_byte(u8 value) { hash = (hash ^ value) * 16777619u; }
static bool live_address(u16 address)
{
#define LIVE(base, length, offset) if((u16)(address-(base)) < (length))return true;
	JOUST_CANONICAL_RAM_REGIONS(LIVE)
#undef LIVE
	return false;
}
static void hash_ram(u16 address, u16 length)
{
	for(u16 i = 0u; i < length; i++){
		if(live_address(address+i))hash_byte(R8(address+i));
	}
}
static void tile_sink(void *context, u8 x, u8 y, u8 tile)
{
	(void)context; tiles[y][x] = tile;
}
static void sprite_sink(void *context, const JoustViewSprite *sprite)
{
	(void)context;
	if(count < 64u){ commands[count++] = *sprite; }
}
#if JOUST_NATIVE_VIDEO
static void span_sink(void *context,u8 x0,u8 x1,u8 y,u8 tile)
{
	(void)context;memset(&tiles[y][x0],tile,x1-x0+1u);
}
#endif
static void snapshot(void)
{
	hash = 2166136261u;
	/* Renderer scratch ($5e-$69), render queue bookkeeping, and MARIA
	 * pointers are presentation side effects, not gameplay state. */
	hash_ram(0x0040u, 0x001Eu);
	hash_ram(0x006Au, 0x002Cu);
	hash_ram(0x0098u, 0x0066u);
	hash_ram(0x014Au, 0x005Bu);
	hash_ram(0x1FF2u, 0x004Au);
	hash_ram(0x2100u, 0x0018u);
	hash_ram(0x2200u, 0x022Bu);
	hash_ram(0x2659u, 0x009Bu);
	count = 0u;
#if JOUST_NATIVE_VIDEO
	JoustView_VisitFrame(tile_sink, sprite_sink, NULL);
	u8 expected_tiles[24][20];
	memcpy(expected_tiles,tiles,sizeof(tiles));
	memset(tiles,0,sizeof(tiles));
	JoustView_VisitBackgroundSpans(tile_sink,span_sink,NULL);
	if(memcmp(expected_tiles,tiles,sizeof(tiles)))abort();
#else
	{
		JoustViewFrame frame;
		JoustView_BuildMode3LikeFrame(&frame);
		for(u8 y = 0u; y < 24u; y++){
			for(u8 x = 0u; x < 20u; x++){ tile_sink(NULL, x, y, frame.tiles[y][x]); }
		}
		for(u8 i = 0u; i < frame.sprite_count; i++){ sprite_sink(NULL, &frame.sprites[i]); }
	}
#endif
	for(u16 i = 0u; i < sizeof(tiles); i++){ hash_byte(((u8 *)tiles)[i]); }
	hash_byte(count);
	for(u16 i = 0u; i < (u16)count * sizeof(commands[0]); i++){
		hash_byte(((u8 *)commands)[i]);
	}
	printf("%08lX\n", (unsigned long)hash);
}

int main(int argc,char **argv)
{
 FILE *states=argc==3 && !strcmp(argv[1],"--states")?fopen(argv[2],"wb"):NULL;
	/* Exercise literal-base fast paths and indices crossing packed gaps. */
#define CHECK_ARRAY(base, length, offset) \
	for(u16 slot=0;slot<256u;slot++){ \
		u16 address=(u16)((base)+slot); \
		if(live_address(address)){ \
			u8 value=canonical_value(address,(u8)(address^0xa5u)); \
			W8Array(base,slot,value); \
			if(R8(address)!=value || R8Array(base,slot)!=R8(address))return 2; \
		} \
	}
	JOUST_CANONICAL_RAM_REGIONS(CHECK_ARRAY)
	CHECK_ARRAY(GameObjectXCoordHi,0,0)
	CHECK_ARRAY(GameObjectYCoordHi,0,0)
#undef CHECK_ARRAY
	for(u8 scenario = 0u; scenario < 16u; scenario++){
		ColdInit();
		W8(PlayerCount, scenario & 1u);
		W8(Difficulty, (scenario >> 1u) & 3u);
		StartNewGameFromMenu();
		/* Cover late waves, all object slots, and scheduler transitions. */
		if(scenario >= 8u){
			W8(Level, (u8)((scenario - 8u) * 7u));
			SetupNextLevel();
		}
		for(u16 frame = 0u; frame < 1200u; frame++){
			InputState input = {0xFFu, 0x80u, 0x80u, 0xFFu};
			if((frame / 90u) & 1u){ input.swcha &= 0x7Bu; }
			else{ input.swcha &= 0xB7u; }
			if((frame % 7u) < 3u){ input.p0_fire = 0u; }
			if((frame % 11u) < 4u){ input.p1_fire = 0u; }
			if(frame == 300u || frame == 320u){ input.console_switches &= 0xF7u; }
			if(frame == 800u){ input.console_switches &= 0xFDu; }
			Platform_SetInput(&input);
			Frame();
			snapshot();
			if(states && (frame==0 || frame==74 || frame==149 || frame==299 || frame==674 || frame==1199)){
			 fputc(scenario,states);fputc(Cpu_GetCarry(),states);
#define EMIT_CANONICAL(base,length,offset) for(u16 k=0;k<length;k++)fputc(R8(base+k),states);
			 JOUST_CANONICAL_RAM_REGIONS(EMIT_CANONICAL)
#undef EMIT_CANONICAL
			}
			if(argc==4 && scenario==(u8)atoi(argv[1]) && frame==(u16)atoi(argv[2])){
				FILE *dump=fopen(argv[3],"wb");
				if(!dump)return 3;
				for(u16 address=0;address<0x2800u;address++)fputc(live_address(address)?R8(address):0,dump);
				fwrite(tiles,1,sizeof(tiles),dump);fwrite(commands,1,count*sizeof(commands[0]),dump);fclose(dump);
			}
		}
	}
 if(states)fclose(states);
	return 0;
}
