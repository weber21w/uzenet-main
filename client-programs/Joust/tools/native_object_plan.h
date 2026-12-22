/* Native two-pass object renderer. Game state supplies geometry on both passes.
 * Only admission bits and the local preview survive the retained-image field.
 * The existing admitted-bird word lends its address to a bounded stack delta
 * while evaluating a candidate; it is published as a bird mask afterward.
 */
u8 joust_native_object_plan[8] __attribute__((used,externally_visible));
JoustPreviewPose joust_native_plan_preview;
u8 joust_native_stream_phase __attribute__((used,externally_visible));
u8 joust_native_candidate_end __attribute__((used,externally_visible));
u8 joust_native_candidate_blits;
u8 joust_native_tile_limit __attribute__((used,externally_visible));
u8 joust_native_command[4] __attribute__((used,externally_visible));
extern u8 joust_network_phase;
struct JoustObjectDelta {u8 count;u8 cells[12];u16 high_bits;};
extern void JoustBlitCommand(void);

/* Disjoint keys for the maximum 63 independently visited object images.
 * Bird riders/feet are generated inside their bird and share its admission. */
extern u8 JoustObjectKey(const JoustViewSprite *);
#define object_key JoustObjectKey
extern void JoustDrawPlannedSprite(void *,const JoustViewSprite *);
#define draw_sprite JoustDrawPlannedSprite

#if !defined(JOUST_C_OBJECT_CONTROL_REFERENCE)
extern void JoustStreamCell(void);
#else
__attribute__((used,externally_visible)) void JoustStreamCell(void){
 if(joust_native_stream_phase==1){JoustBlitCommand();return;}
 u16 stats=JoustMarkCellsAndBlits(joust_native_command,1,tile_map);
 joust_native_candidate_blits+=(u8)(stats>>8);
}
#endif

#if !defined(JOUST_C_OBJECT_PLAN_REFERENCE)
extern void JoustPlanSprite(void *,const JoustViewSprite *);
#define plan_sprite JoustPlanSprite
#else
static void plan_sprite(void *context,const JoustViewSprite *s){
 u8 key=object_key(s);if(key>=63)return;
 struct JoustObjectDelta delta;delta.count=0;delta.high_bits=0;
 admitted_birds=(u16)&delta;
 u16 old_work=planned_work;u8 old_count=sprite_count;
 joust_native_candidate_blits=0;joust_native_candidate_end=old_count;
 JoustPutSprite(context,s);
 u8 end=joust_native_candidate_end;
 if(end==old_count)return;
 u8 reason=0;
 u8 blits=planned_blits+joust_native_candidate_blits;
 if(end==255)reason=1;
 else if(delta.count==255 || tile_count+delta.count>joust_native_tile_limit)reason=2;
 else if(key>1u && CompositorLines(planned_work,tile_count+delta.count,blits)+13u>262u-FRAME_LINES)reason=3;
 if(reason){
  planned_work=old_work;joust_native_rejected[reason-1]++;
  u8 n=delta.count==255?12:delta.count;
  while(n){u16 cell=delta.cells[--n]|(delta.high_bits&0x8000u?256u:0u);delta.high_bits<<=1;tile_map[cell>>3]&=(u8)~(1u<<(cell&7));}
  /* Keep trying later candidates; only the live time guard stops traversal. */
  return;
 }
 sprite_count=end;planned_blits=blits;
 joust_native_sprite_overflow=(joust_native_sprite_overflow&128u)|(tile_count+delta.count);
 joust_native_object_plan[key>>3]|=1u<<(key&7);
}
#endif

#if !defined(JOUST_C_OBJECT_CONTROL_REFERENCE)
extern void JoustObjectPlanReset(void);
extern void JoustPlanObjects(void);
extern u8 *JoustBorrowWorkspace(void);
#else
static bool draw_room(void *context){(void)context;return true;}

static bool JoustTransferActive(void){
#if WITH_UZENET
 return joust_network_phase>=JNET_UPLOAD && joust_network_phase<=JNET_JOIN_COMMIT;
#else
 return false;
#endif
}
static void JoustObjectPlanReset(void){
 memset(joust_native_object_plan,0,sizeof joust_native_object_plan);
 joust_native_stream_phase=0;
 joust_native_tile_limit=RAM_TILES_COUNT;
 /* Last 152 bytes borrow five tiles for lobby, names, scores or join upload.
  * These bytes are never a second permanent allocation. */
 if(JoustFrontend_Title() || (joust_frontend_mode&3u)==3u ||
    JoustTransferActive())
  joust_native_tile_limit=RAM_TILES_COUNT-5;
}
static void JoustPlanObjects(void){
 seed_background();
 extern u8 JoustCountBackgroundCells(const u8 *,u8);
 joust_native_sprite_overflow=JoustCountBackgroundCells(tile_map,sizeof(tile_map));
 planned_work=tile_count*8u;
 JoustPreview_Build(&joust_native_plan_preview);
 if(!JoustTransferActive())
  JoustView_VisitSpriteCommands(plan_sprite,&joust_native_plan_preview,rotation,sprite_room);
 admitted_birds=(u16)joust_native_object_plan[0]|((u16)(joust_native_object_plan[1]&3u)<<8);
}
void ProcessSprites(void){
 joust_native_blit_count=0;
 extern u8 i;i=0;
 if(!JoustFrontend_Title()){
  joust_native_stream_phase=1;
  JoustView_VisitSpriteCommands(draw_sprite,&joust_native_plan_preview,rotation,draw_room);
 }
 rotation++;
}

/* Detach the borrowed tail from the retained image before a producer writes
 * a request, cached name or score table. Network pumping is suspended only
 * between completed planning and composition, so this cannot invalidate a
 * candidate plan halfway through drawing it. */
u8 *JoustBorrowWorkspace(void){
 if(joust_native_tile_limit>RAM_TILES_COUNT-5){
  joust_native_tile_limit=RAM_TILES_COUNT-5;
  for(u16 n=0;n<VRAM_SIZE;n++)if(vram[n]>=RAM_TILES_COUNT-5 && vram[n]<128)vram[n]=128;
 }
 return (u8 *)sprites;
}
#endif
