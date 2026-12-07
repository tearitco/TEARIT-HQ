/* cline_job_op - run ONE bounded job on the free `cline` worker and judge it by script (skill cline-free-worker).
 * This cline build reads neither .clinerules nor hook files (probed 2026-12-07), so the house rules are enforced here:
 *   - RULES.md is prepended to the prompt; the worker runs only inside <jobdir> (a scratch COPY, never the live repo)
 *   - after the run: input files byte-identical (FNV-1a 64), no file besides inputs, outputs, TASK.txt, NOTES.txt,
 *     every output exists, is non-empty, has no code fence, and no line over --maxline characters (bytes, UTF-8 safe check)
 * usage: cline_job_op <jobdir> --rules <RULES.md> --inputs a,b --outputs x,y [--maxline N] [--timeout S]
 * <jobdir>/TASK.txt is the brief. Exit 0 pass, 2 usage/unsafe, 3 missing, 6 judged FAIL or worker failed. Prints one PASS/FAIL line per check.
 * It never retries (free quota). A pass means the SHAPE is right; a person still reads every line. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/stat.h>

#define MAXF 16
static char *in_[MAXF], *out_[MAXF]; static int nin, nout;
static unsigned long long in_h[MAXF];

static int safe_name(const char *s){ if(!*s||*s=='.'||strlen(s)>80) return 0; for(;*s;s++) if(!((*s>='a'&&*s<='z')||(*s>='A'&&*s<='Z')||(*s>='0'&&*s<='9')||*s=='_'||*s=='-'||*s=='.')) return 0; return 1; }
static int split(char *csv, char **v){ int n=0; for(char *p=strtok(csv,","); p&&n<MAXF; p=strtok(NULL,",")){ if(!safe_name(p)) return -1; v[n++]=p; } return n; }
static char *slurp(const char *p, long *n){ FILE *f=fopen(p,"rb"); if(!f) return NULL; fseek(f,0,SEEK_END); long z=ftell(f); fseek(f,0,SEEK_SET); char *b=malloc(z+1); if(!b){fclose(f);return NULL;} if(fread(b,1,z,f)!=(size_t)z){fclose(f);free(b);return NULL;} b[z]=0; fclose(f); *n=z; return b; }
static unsigned long long fnv(const char *b, long n){ unsigned long long h=1469598103934665603ULL; for(long i=0;i<n;i++){ h^=(unsigned char)b[i]; h*=1099511628211ULL; } return h; }
static int in_list(const char *n){ for(int i=0;i<nin;i++) if(!strcmp(n,in_[i])) return 1; for(int i=0;i<nout;i++) if(!strcmp(n,out_[i])) return 1; return !strcmp(n,"TASK.txt")||!strcmp(n,"NOTES.txt"); }
static int fails;
static void chk(int ok, const char *what, const char *who){ printf("%s %s %s\n", ok?"PASS":"FAIL", what, who); if(!ok) fails++; }

int main(int argc, char **argv){
  const char *job=NULL,*rules=NULL; char *ins=NULL,*outs=NULL; int maxline=0, tmo=240;
  if(argc<2){ fputs("usage: cline_job_op <jobdir> --rules F --inputs a,b --outputs x,y [--maxline N] [--timeout S]\n",stderr); return 2; }
  job=argv[1];
  for(int i=2;i+1<argc;i+=2){ if(!strcmp(argv[i],"--rules")) rules=argv[i+1]; else if(!strcmp(argv[i],"--inputs")) ins=strdup(argv[i+1]); else if(!strcmp(argv[i],"--outputs")) outs=strdup(argv[i+1]); else if(!strcmp(argv[i],"--maxline")) maxline=atoi(argv[i+1]); else if(!strcmp(argv[i],"--timeout")) tmo=atoi(argv[i+1]); else { fprintf(stderr,"unknown option %s\n",argv[i]); return 2; } }
  if(!rules||!outs||tmo<10||tmo>900){ fputs("need --rules and --outputs; timeout 10..900\n",stderr); return 2; }
  if(!ins) ins=strdup("");
  nin = *ins ? split(ins,in_) : 0; nout=split(outs,out_);
  if(nin<0||nout<=0){ fputs("unsafe or empty file name list\n",stderr); return 2; }
  if(strstr(job,"/.git")||strncmp(job,"/tmp/",5)) { fputs("jobdir must be a scratch folder under /tmp/ (never the live repo)\n",stderr); return 2; }
  char p[4096]; long n; char *task, *rl;
  snprintf(p,sizeof p,"%s/TASK.txt",job); task=slurp(p,&n); if(!task){ fputs("missing TASK.txt\n",stderr); return 3; }
  rl=slurp(rules,&n); if(!rl){ fputs("missing rules file\n",stderr); return 3; }
  for(int i=0;i<nin;i++){ snprintf(p,sizeof p,"%s/%s",job,in_[i]); char *b=slurp(p,&n); if(!b){ fprintf(stderr,"missing input %s\n",in_[i]); return 3; } in_h[i]=fnv(b,n); free(b); }
  size_t cap=strlen(rl)+strlen(task)+strlen(outs)+256; char *prompt=malloc(cap);
  snprintf(prompt,cap,"%s\nOUTPUTS (the only files you may create): %s\n\nTASK:\n%s\n",rl,outs,task);
  char t[16]; snprintf(t,sizeof t,"%d",tmo-10);
  pid_t pid=fork();
  if(pid==0){ char *av[]={"cline","-t",t,"--cwd",(char*)job,prompt,NULL}; freopen("/dev/null","w",stdout); execvp("cline",av); _exit(127); }
  int st=0, left=tmo; pid_t r;
  while((r=waitpid(pid,&st,WNOHANG))==0 && left>0){ sleep(1); left--; }
  if(r==0){ kill(pid,SIGKILL); waitpid(pid,&st,0); chk(0,"worker finished within timeout",job); }
  else chk(WIFEXITED(st)&&WEXITSTATUS(st)==0,"worker exit 0",job);
  for(int i=0;i<nin;i++){ snprintf(p,sizeof p,"%s/%s",job,in_[i]); char *b=slurp(p,&n); chk(b&&fnv(b,n)==in_h[i],"input byte-identical",in_[i]); free(b); }
  DIR *d=opendir(job); struct dirent *e; int stray=0;
  while(d&&(e=readdir(d))){ if(e->d_name[0]=='.') continue; if(!in_list(e->d_name)){ chk(0,"no stray file",e->d_name); stray=1; } }
  if(d) closedir(d); if(!stray) chk(1,"no stray file",job);
  for(int i=0;i<nout;i++){
    snprintf(p,sizeof p,"%s/%s",job,out_[i]); char *b=slurp(p,&n);
    if(!b||n==0){ chk(0,"output exists and non-empty",out_[i]); free(b); continue; }
    chk(1,"output exists and non-empty",out_[i]);
    chk(!strstr(b,"```"),"no code fence",out_[i]);
    int longest=0, cur=0; for(long k=0;k<n;k++){ if(b[k]=='\n'){ if(cur>longest) longest=cur; cur=0; } else if(((unsigned char)b[k]&0xC0)!=0x80) cur++; }
    if(cur>longest) longest=cur;
    if(maxline){ char w[64]; snprintf(w,sizeof w,"longest line %d <= %d",longest,maxline); chk(longest<=maxline,w,out_[i]); }
    free(b);
  }
  printf("%s cline_job_op (shape only: read every line yourself)\n", fails?"RESULT FAIL":"RESULT PASS");
  return fails?6:0;
}
