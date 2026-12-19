#include <stdio.h>
#include "../src/game.h"
int mock_fx(int what);
static void shot(const char *n){const unsigned *c=game_render();FILE*o=fopen(n,"wb");fprintf(o,"P6\n375 320\n255\n");
 for(int y=0;y<320;y++)for(int x=0;x<375;x++){unsigned p=GAME_PX(c,x,y);fputc(p>>16&255,o);fputc(p>>8&255,o);fputc(p&255,o);}fclose(o);}
static void step(void){game_bot();game_step();game_render();}
int main(void){
  game_save_t sv={SAVE_MAGIC,312,4,2,0}; sv.check=sv.magic^sv.best*2654435761u^sv.seen*40503u^sv.sel*97u^0x5a17u;
  game_init(&sv,3); for(int i=0;i<30;i++){game_step();game_render();}
  game_input("k d 223"); game_input("k u 223"); for(int i=0;i<2;i++){game_step();game_render();} shot("/tmp/mk-title-slide.ppm");
  for(int i=0;i<12;i++){game_step();game_render();} shot("/tmp/mk-title.ppm");
  game_input("k d 222"); game_input("k u 222"); for(int i=0;i<12;i++){game_step();game_render();}
  game_input("k d 222"); game_input("k u 222"); for(int i=0;i<12;i++){game_step();game_render();}
  game_input("k d 218"); game_input("k u 218");
  int f=0; while(f<4000 && game_score()<4){step();f++;}
  while(f<8000 && mock_fx(0)!=11){step();f++;} shot("/tmp/mk-land.ppm");
  game_cheat_score(70); step(); step(); shot("/tmp/mk-pop.ppm");
  mock_fx(1); for(int i=0;i<18;i++) step(); shot("/tmp/mk-lick.ppm");
  printf("ok f=%d score=%d state=%d\n",f,game_score(),game_state_id()); return 0;}
