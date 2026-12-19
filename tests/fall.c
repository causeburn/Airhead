#include <stdio.h>
#include "../src/game.h"
int main(void){ /* steer off the very first platform before landing: must be eaten */
  game_init(0,1); for(int i=0;i<25;i++)game_step();
  game_input("k d 218"); game_input("k u 218"); game_input("k d 223");
  int f=0; while(game_state_id()!=5 && f<3000){game_step();f++;}
  printf("start-fall: state %d after %d frames\n",game_state_id(),f);
  game_input("k u 223");
  return game_state_id()!=5; }
