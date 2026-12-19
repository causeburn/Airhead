#include <stdio.h>
#include "../src/game.h"
static void shot(const char *n){const unsigned *c=game_render();FILE*o=fopen(n,"wb");fprintf(o,"P6\n375 320\n255\n");
 for(int y=0;y<320;y++)for(int x=0;x<375;x++){unsigned p=GAME_PX(c,x,y);fputc(p>>16&255,o);fputc(p>>8&255,o);fputc(p&255,o);}fclose(o);}
static void run(int n){for(int i=0;i<n;i++){game_bot();game_step();}}
int main(void){ game_init(0,1); for(int i=0;i<25;i++)game_step();
  game_input("k d 218"); game_input("k u 218");
  run(40); game_input("k d 223"); for(int i=0;i<20;i++)game_step(); shot("/tmp/e-right.ppm"); game_input("k u 223");
  game_input("k d 222"); for(int i=0;i<20;i++)game_step(); shot("/tmp/e-left.ppm"); game_input("k u 222");
  for(int i=0;i<120;i++){game_step(); if(i>=60 && i%3==0){char n[40];snprintf(n,40,"/tmp/e-b%02d.ppm",i);shot(n);}}
  printf("state %d\n",game_state_id()); return 0;}
