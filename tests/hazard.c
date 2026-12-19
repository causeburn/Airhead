#include <stdio.h>
#include "../src/game.h"
static void shot(const char *n){const unsigned *c=game_render();FILE*o=fopen(n,"wb");fprintf(o,"P6\n375 320\n255\n");
 for(int y=0;y<320;y++)for(int x=0;x<375;x++){unsigned p=GAME_PX(c,x,y);fputc(p>>16&255,o);fputc(p>>8&255,o);fputc(p&255,o);}fclose(o);}
int main(void){ /* from floor 200 a black floor turns up once in 50; the bot avoids it, a bot steering onto it dies */
  game_init(0,7); for(int i=0;i<25;i++)game_step(); game_input("k d 218"); game_input("k u 218");
  for(int i=0;i<10;i++){game_bot();game_step();}
  game_cheat_score(200);
  int seen=0, shots=0, f=0;
  for(f=0;f<40000 && game_state_id()!=5;f++){ game_bot(); game_step();
    int z=game_hazard_z(); if(z>=0){ if(!seen) printf("black floor appeared at score %d\n",game_score()); seen++;
      if(z<1500 && z>900 && !shots){game_render(); shot("/tmp/hazard.ppm"); shots=1;} } else if(seen) {seen=0; shots=0;}
  }
  printf("bot: score %d state %d after %d frames, hazard z %d\n",game_score(),game_state_id(),f,game_hazard_z()); return 0;}
