#include <stdio.h>
#include "../src/game.h"
static void shot(const char *n){const unsigned *c=game_render();FILE*o=fopen(n,"wb");fprintf(o,"P6\n375 320\n255\n");
 for(int y=0;y<320;y++)for(int x=0;x<375;x++){unsigned p=GAME_PX(c,x,y);fputc(p>>16&255,o);fputc(p>>8&255,o);fputc(p&255,o);}fclose(o);}
int main(void){ /* steer onto the black floor: must be eaten */
  game_init(0,7); for(int i=0;i<25;i++)game_step(); game_input("k d 218"); game_input("k u 218");
  for(int i=0;i<10;i++){game_bot();game_step();}
  game_cheat_score(200); int k=0, f;
  for(f=0;f<40000 && game_state_id()!=5;f++){ int z=game_hazard_z();
    if(z>=0 && z<2600) game_steer_to_hazard(); else game_bot();
    game_step(); z=game_hazard_z();
    if(z>=0 && z<3000 && f%6==0 && k<8){char n[32];snprintf(n,32,"/tmp/hz%d.ppm",k++);shot(n);} }
  printf("aimed at the black floor: state %d at score %d (5 = eaten)\n",game_state_id(),game_score());
  return game_state_id()!=5; }
