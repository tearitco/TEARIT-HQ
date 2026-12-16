/* cline_job_op - run ONE bounded job on the free `cline` worker and judge it by script (skill cline-free-worker).
 * This cline build reads neither .clinerules nor hook files (probed 2026-12-07), so the house rules are enforced here:
 *   - RULES.md is prepended to the prompt; the worker runs only inside <jobdir> (a scratch COPY, never the live repo)
 *   - after the run: input files byte-identical (FNV-1a 64), no file besides inputs, outputs, TASK.txt, NOTES.txt,
 *     every output exists, is non-empty, has no code fence, and no line over --maxline characters (bytes, UTF-8 safe check)
 * usage: cline_job_op <jobdir> --rules <RULES.md> --inputs a,b --outputs x,y [--maxline N] [--timeout S]
 *                     [--judge <kinds|concept> [--judge-args "--rows 10"]] [--repair 0|1] [--ledger <file>] [--type <job type>]
 * <jobdir>/TASK.txt is the brief. Exit 0 pass, 2 usage/unsafe, 3 missing, 6 judged FAIL or worker failed. Prints one PASS/FAIL line per check.
 * TEACHING (D228, design 17.ai/TEACHING-CLINE-...): --judge runs `cline_judge_op <judge> <first output> <judge-args>` after the shape checks; its `FAIL | rule | where | what` lines are the teaching signal.
 * --repair 1 (the most allowed; the free quota is small) runs the worker ONE more time when attempt 1 failed, with those lines appended to TASK.txt ("fix only these"); the second verdict is final.
 * --ledger appends one row per attempt `JOB | epoch | type | attempt | pass|fail | seconds` (capped: past 64 KB the last 400 rows are kept); cline_judge_op weights replays it. The worker binary is `cline`
 * unless env CLINE_BIN names another (the harness uses a stand-in so no network and no quota is touched). Without --repair it never retries. A pass means the SHAPE (and the judge) is right; a person still reads every line. */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <signal.h>
#include <time.h>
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

/* the ledger: append one row, keep it capped */
static void ledger_add(const char *file, const char *type, long epoch, int attempt, int pass, long secs){
  if(!file) return;
  struct stat st; if(!stat(file,&st) && st.st_size>65536){ long n; char *b=slurp(file,&n); if(b){ int lines=0; for(long i=0;i<n;i++) if(b[i]=='\n') lines++; int skip=lines>400?lines-400:0; char *p=b; while(skip>0&&*p){ if(*p=='\n') skip--; p++; } FILE *o=fopen(file,"w"); if(o){ fputs(p,o); fclose(o); } free(b); } }
  FILE *f=fopen(file,"a"); if(!f) return; fprintf(f,"JOB | %ld | %s | %d | %s | %ld\n",epoch,type,attempt,pass?"pass":"fail",secs); fclose(f);
}

/* one attempt: the worker, then the shape checks; returns the judge's output (malloc'd, may be empty) in *judge_out */
static void attempt(const char *job, const char *prompt, int tmo, int maxline, const char *judge, const char *judge_args, char **judge_out){
  char t[16], p[4096]; long n; snprintf(t,sizeof t,"%d",tmo-10);
  const char *wb=getenv("CLINE_BIN"); if(!wb||!*wb) wb="cline";
  fflush(stdout);   /* the child inherits unflushed stdio: without this its freopen re-wrote the parent's pending lines into the log (seen 2026-12-08: the repair lines twice) */
  pid_t pid=fork();
  if(pid==0){ char *av[]={(char*)wb,"-t",t,"--cwd",(char*)job,(char*)prompt,NULL}; if(!freopen("/dev/null","w",stdout)) _exit(127); execvp(wb,av); _exit(127); }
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
  *judge_out=strdup("");
  if(judge){
    char self[4096]; ssize_t sl=readlink("/proc/self/exe",self,sizeof self-1); if(sl<=0){ chk(0,"judge binary located",judge); return; } self[sl]=0; char *sl2=strrchr(self,'/'); if(sl2) *sl2=0;
    char cmd[8192]; snprintf(cmd,sizeof cmd,"'%s/cline_judge_op.+x' %s '%s/%s' %s 2>&1",self,judge,job,out_[0],judge_args?judge_args:"");
    FILE *pf=popen(cmd,"r"); size_t cap=1<<14, len=0; char *o=malloc(cap); o[0]=0; char ln[1024];
    while(pf&&fgets(ln,sizeof ln,pf)){ size_t l=strlen(ln); if(len+l+1<cap){ memcpy(o+len,ln,l+1); len+=l; } }
    int rc=pf?pclose(pf):-1; chk(rc==0,"judge verdict",judge);
    free(*judge_out); *judge_out=o; fputs(o,stdout);
  }
}

int main(int argc, char **argv){
  const char *job=NULL,*rules=NULL,*judge=NULL,*judge_args=NULL,*ledger=NULL,*type=NULL; char *ins=NULL,*outs=NULL; int maxline=0, tmo=240, repair=0;
  if(argc<2){ fputs("usage: cline_job_op <jobdir> --rules F --inputs a,b --outputs x,y [--maxline N] [--timeout S] [--judge kinds|concept [--judge-args \"...\"]] [--repair 0|1] [--ledger F] [--type T]\n",stderr); return 2; }
  job=argv[1];
  for(int i=2;i+1<argc;i+=2){ if(!strcmp(argv[i],"--rules")) rules=argv[i+1]; else if(!strcmp(argv[i],"--inputs")) ins=strdup(argv[i+1]); else if(!strcmp(argv[i],"--outputs")) outs=strdup(argv[i+1]); else if(!strcmp(argv[i],"--maxline")) maxline=atoi(argv[i+1]); else if(!strcmp(argv[i],"--timeout")) tmo=atoi(argv[i+1]);
    else if(!strcmp(argv[i],"--judge")) judge=argv[i+1]; else if(!strcmp(argv[i],"--judge-args")) judge_args=argv[i+1]; else if(!strcmp(argv[i],"--repair")) repair=atoi(argv[i+1]); else if(!strcmp(argv[i],"--ledger")) ledger=argv[i+1]; else if(!strcmp(argv[i],"--type")) type=argv[i+1];
    else { fprintf(stderr,"unknown option %s\n",argv[i]); return 2; } }
  if(!rules||!outs||tmo<10||tmo>900||repair<0||repair>1){ fputs("need --rules and --outputs; timeout 10..900; repair 0 or 1 (never more: the free quota is small)\n",stderr); return 2; }
  if(judge&&strcmp(judge,"kinds")&&strcmp(judge,"concept")){ fputs("judge must be kinds or concept\n",stderr); return 2; }
  if(judge_args){ for(const char *c=judge_args;*c;c++) if(!((*c>='a'&&*c<='z')||(*c>='A'&&*c<='Z')||(*c>='0'&&*c<='9')||*c==' '||*c=='-'||*c=='_'||*c=='/'||*c=='.')) { fputs("unsafe character in --judge-args\n",stderr); return 2; } }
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
  char *jo=NULL; time_t t0=time(NULL); const time_t job_t0=t0;   /* ONE job id for every attempt: the ledger groups by it */
  attempt(job,prompt,tmo,maxline,judge,judge_args,&jo);
  ledger_add(ledger,type?type:(judge?judge:"shape"),(long)job_t0,1,!fails,(long)(time(NULL)-t0));
  if(fails && repair){
    /* ONE repair round: the script's own words go back to the worker, nothing else changes */
    char fb[8192]; size_t fl=0; fb[0]=0; for(char *l=strtok(jo,"\n"); l && fl<sizeof fb-300; l=strtok(NULL,"\n")) if(!strncmp(l,"FAIL",4)) fl+=(size_t)snprintf(fb+fl,sizeof fb-fl,"%s\n",l);
    if(!fl) snprintf(fb,sizeof fb,"FAIL | shape | files | a shape check failed (see the file list in OUTPUTS)\n");
    size_t c2=strlen(prompt)+strlen(fb)+400; char *p2=malloc(c2);
    snprintf(p2,c2,"%s\nREPAIR ROUND (the last one): a script judged your files and found exactly these problems. Fix ONLY these, keep everything else as it is, do not add or delete rows unless a line below says so, and write the same OUTPUTS again:\n%s\n",prompt,fb);
    { int pl=0; for(const char *q=fb;*q;q++) if(*q=='\n') pl++; printf("REPAIR round 1: %d problem line(s) sent back to the worker\n",pl); }
    fails=0; free(jo); jo=NULL; t0=time(NULL);
    attempt(job,p2,tmo,maxline,judge,judge_args,&jo);
    ledger_add(ledger,type?type:(judge?judge:"shape"),(long)job_t0,2,!fails,(long)(time(NULL)-t0));
  }
  printf("%s cline_job_op (shape%s only: read every line yourself)\n", fails?"RESULT FAIL":"RESULT PASS", judge?" and judge":"");
  return fails?6:0;
}
