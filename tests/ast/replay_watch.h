/* Temporary probe-only input replay. Checkpoints are observations, not seeds. */
#ifndef AST_REPLAY_WATCH_H
#define AST_REPLAY_WATCH_H
#include "perturbation_watch.h"
static FILE *replay_file;
static void replay_init(void) {
  const char *path=getenv("AST_REPLAY_INPUT");
  if(path) { replay_file=fopen(path,"r"); assert(replay_file); }
}
static uint16 replay_input(unsigned week,unsigned id,unsigned frame,uint16 proposed) {
  if(!replay_file)return proposed;
  char line[100]; unsigned w,i,f,v; int n=0;
  if(!fgets(line,sizeof(line),replay_file) ||
     sscanf(line,"%u,%u,%u,%x%n",&w,&i,&f,&v,&n)!=4 ||
     line[n]!='\n' || line[n+1]!='\0' || w!=week || i!=id || f!=frame || v>0xffff) {
    fprintf(stderr,"REPLAY_INPUT_ERROR,%u,%u,%u\n",week,id,frame); exit(3);
  }
  return (uint16)v;
}
static void replay_finish(void) {
  if(replay_file) {
    if(fgetc(replay_file)!=EOF || ferror(replay_file)) {
      fprintf(stderr,"REPLAY_INPUT_TRAILING\n");exit(3);
    }
    assert(fclose(replay_file)==0);
  }
}
#endif
