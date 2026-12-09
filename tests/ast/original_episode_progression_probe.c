// Native host progression smoke: controller input only, no state seeding.
// Explicit private SRAM output; no original-frame or dungeon-completion claim.
#include "src/ast_host.h"
#include "src/ast_save.h"
#include <string.h>
#include "src/zelda_rtl.h"
#include "src/config.h"
#include "src/sprite.h"
#include "src/variables.h"
#include <stdio.h>
#include <stdlib.h>
Config g_config;
void ZeldaApuLock(void) {}
void ZeldaApuUnlock(void) {}
static unsigned frame;
static unsigned input;
static void State(const char *label) {
  fprintf(stderr, "%s frame=%u minute=%u ticks=%u module=%02x/%02x/%02x room=%04x screen=%04x xy=%04x,%04x input=%04x handler=%02x completed=%u\n",label,frame,g_ram[0x1ffff],WORD(g_ram[0x1fffa]),main_module_index,submodule_index,subsubmodule_index,dungeon_room_index,overworld_screen_index,link_x_coord,link_y_coord,input,link_player_handler_state,ZeldaAstEpisodeCompleted());
}
void Die(const char *error) { State("BLOCKER"); fprintf(stderr,"Die: %s\n",error); exit(1); }
static uint8 Counter(void *context) { (void)context; return 0xff; }
int main(int argc, char **argv) {
  bool preview=false;
  int rc=AstHostPrepare(argc-1,argv+1,&preview);
  if(rc || !preview || g_zenv.ast_reference_seeded || g_ram[0x1fff9]<1 || g_ram[0x1fff9]>4) return 2;
  Sprite_SetAstCounterSource(Counter,NULL);
  unsigned week=g_ram[0x1fff9];
  static const uint16 exit_x[]={0x278,0x1d78,0x178,0x1cf8};
  bool started=false, outside=false, bee_seen=false, bee_ended=false;
  const char *route=getenv("AST_PROGRESSION_ROUTE");
  bool dungeon=route && !strcmp(route,"dungeon");
  bool eastern=dungeon || (route && !strcmp(route,"eastern"));
  if(!route || (!eastern && strcmp(route,"idle")) || (week!=1 && eastern)) return 2;
  const char *save_out=NULL;
  for(int i=1;i+1<argc;i++) if(!strcmp(argv[i],"--save-out")) save_out=argv[i+1];
  if(!save_out) return 2;
  unsigned waypoint=0,stuck=0,px=0,py=0;
  // Controller waypoints derived from the authenticated original entrance
  // record and loaded collision map. Never mutate coordinates or inventory.
  static const unsigned path[][2]={{3824,1864},{3824,1880},{3856,1880},{3856,1784},{3920,1784},{3920,1578}};
  unsigned outdoor=0, last_minute=~0u, last_module=~0u, last_sub=~0u;
  for(frame=0;frame<240000;frame++) {
    unsigned module=ZeldaGetMainModule();
    if(ZeldaAstEpisodeCompleted()) {
      if(dungeon || (week==3 && (!bee_seen || !bee_ended))) return 1;
      State("EPISODE_END");
      if (!started || !outside || (eastern && outdoor < 1525) || !AstHostFlushSave(true)) return 1;
      uint8 image[kAstSaveSize];
      if (AstSaveRead(save_out,image)!=kAstSaveOk || g_zenv.sram_size!=sizeof(image) || memcmp(image,g_zenv.sram,sizeof(image))) return 1;
      puts("TERMINAL_SAVE matched native SRAM");
      return 0;
    }
    bool control=module==7 && !submodule_index && !link_player_handler_state && !flag_is_link_immobilized && !player_sleep_in_bed_state && !link_pose_for_item && !messaging_module && (week!=1 || dialogue_message_index==0xaa);
    if(control) started=true;
    if(module==9 && !submodule_index && !player_is_indoors) {
      if(!outside) State("NATURAL_EXIT");
      outside=true; outdoor++;
    }
    if(week==3 && g_ram[0x1e0a] && !bee_seen) {
      for(int k=0;k<16;k++) if(sprite_state[k] && sprite_type[k]==0xb2 && sprite_head_dir[k]) {
        State("BROADCAST_BEE_ACTIVE");bee_seen=true;break;
      }
    }
    if(week==3 && bee_seen && !g_ram[0x1e0a] && !bee_ended) {
      State("BROADCAST_BEE_EVENT_ENDED");bee_ended=true;
    }
    input=0;
    if(module==14 && frame%(week==4?8:2)==0) input=0x100;
    else if(started && module==7 && !submodule_index && !outside) input=link_x_coord>exit_x[week-1]+1?0x40:link_x_coord+1<exit_x[week-1]?0x80:0x20;
    else if(eastern && outside && module==9 && !submodule_index && outdoor<=1525) {
      unsigned f=outdoor-1;
      if(f<162) {
        unsigned lf=f+37;
        input=lf<38?0:lf<58?0x20:lf<78?0x80:lf<98?0x10:lf<118?0x40:
            lf<138?0x90:lf<158?0xa0:lf<178?0x60:lf<198?0x50:0;
      } else {
        static const unsigned spans[][2]={{27,128},{104,16},{125,64},{236,16},{333,128},{504,32},{519,160},{606,128},{627,32},{643,160},{656,128},{854,32},{918,128},{1322,16},{1363,64}};
        unsigned n=f-162,w=0;while(n>=spans[w][0])w++;
        input=spans[w][1];
      }
      if(outdoor==163||outdoor==1525) State("EASTERN_ROUTE");
    }
    if(dungeon && outside && module==9 && !submodule_index && outdoor>1525){
      while(waypoint<sizeof(path)/sizeof(*path) && abs((int)link_x_coord-(int)path[waypoint][0])<=1 && abs((int)link_y_coord-(int)path[waypoint][1])<=1){State("WAYPOINT");waypoint++;stuck=0;}
      if(waypoint==sizeof(path)/sizeof(*path)){State("ENTRANCE_TARGET");return 1;}
      int dx=(int)path[waypoint][0]-link_x_coord,dy=(int)path[waypoint][1]-link_y_coord;
      input=abs(dx)>1?(dx<0?0x40:0x80):dy<0?0x10:0x20;
      if(px==link_x_coord&&py==link_y_coord){if(++stuck>60){State("STUCK");fprintf(stderr,"waypoint=%u\n",waypoint);return 1;}}else stuck=0;
      px=link_x_coord;py=link_y_coord;
    }
    if(dungeon && outside && module==7 && !submodule_index && player_is_indoors && !link_player_handler_state && !flag_is_link_immobilized && !messaging_module){
      State("DUNGEON_CONTROL");
      fprintf(stderr,"entrance=%02x sword=%u health=%u\n",which_entrance,link_sword_type,g_ram[0xf36f]);
      if(which_entrance!=2 || dungeon_room_index!=0x54) return 1;
      puts("NATURAL_DUNGEON_ENTRY room=54 entrance=02");return 0;
    }
    if(module!=last_module || submodule_index!=last_sub || g_ram[0x1ffff]!=last_minute || frame%600==0) State("PROGRESS");
    last_module=module;last_sub=submodule_index;last_minute=g_ram[0x1ffff];
    if(!AstHostAdvanceOpeningFrame(input)) { State("FAILED_FRAME"); return 1; }
    if(g_zenv.ast_reference_seeded) return 2;
    if(!outside && frame>=3000) { State("NO_EXIT"); return 1; }
  }
  State("NO_COMPLETION"); return 1;
}
