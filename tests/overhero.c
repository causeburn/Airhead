#include <stdio.h>
#include "../src/game.h"
int main(void){ /* reach floor 100 by cheat, fall off, shoot the sign with the hero unlock */
  game_init(0,1); for(int i=0;i<25;i++)game_step();
  game_input("k d 218"); game_input("k u 218");
  for(int i=0;i<5;i++)game_step();
  game_cheat_score(103); game_input("k d 223");
  int f=0; while(game_state_id()!=6 && f<3000){game_step();f++;}
  for(int i=0;i<60;i++)game_step();
  const unsigned *c=game_render(); FILE *o=fopen("/tmp/overhero.ppm","wb"); fprintf(o,"P6\n375 320\n255\n");
  for(int y=0;y<320;y++)for(int x=0;x<375;x++){unsigned p=GAME_PX(c,x,y);fputc(p>>16&255,o);fputc(p>>8&255,o);fputc(p&255,o);}
  fclose(o); printf("state %d\n",game_state_id()); return 0; }
