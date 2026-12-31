/* dsr_player_market.h - mode "market" of dsr_player_op: nobody plays, months pass, and the prices are measured the way the reference game's saved games
 * were: how much a company and the market move in a month, and what stocks at each price to book did over the next 8 months. SEEN there: company 10 to 14%,
 * market 4 to 8%, month to month +0.05 to +0.14, 41% of the stocks under 0.8 of book were higher after 8 months. Run it after any change to dsr_prices.h. */
static int mk_up(const void*a,const void*b){double x=*(double*)a,y=*(double*)b;return x<y?-1:x>y;}
static int market(int base, int seeds, int M) { if (M > 439) M = 439;
    if (M < 30) M = 30;
 static double pr[200][440],bk[200][440],g[7][440],rt[440],idx[440];
    static double b[7][40000];
    int nb[7]={0};
    double lo[]={0,.8,1,1.5,2,3,4,99};
    double msd=0,mc=0;int mn=0;
    double gl[7],gh[7],gs[7]={0},gm[7]={0};
    int gn=0;
   
    for(int k=0;k<7;k++){gl[k]=1e18;gh[k]=0;} double rl=1e9,rh=0,rm=0;
    double vr=0;int vn=0;
    int cheapup=0,lw=0,ln=0;      /* everything under its book */
    double sx=0,sy=0,sxx=0,syy=0,sxy=0;long nn=0;
   

    for(int s=0;s<seeds;s++){ lay_table(base+s*77);
    dsr_load(pg,&G);
    pl_press("new",0);
    if(G.rules<3){printf("rules %d\n",G.rules);}
    for(int m=0;m<M;m++){
    for(int i=0;i<G.n;i++){pr[i][m]=G.co[i].shares?(double)G.co[i].price:0;bk[i][m]=(double)G.co[i].book;}
    for(int k=0;k<7;k++)g[k][m]=(double)G.ap[k];
    rt[m]=(double)G.rate;
    idx[m]=(double)dsr_econ(&G,0);
    dsr_month(&G);
    G.cash=100000000;
    G.debt=0;
    G.out=0;
    G.report[0]=0;
    }
  double q[200];int nq=0;
   
    for(int i=0;i<G.n;i++) if(pr[i][M-1]>0) q[nq++]=pr[i][M-1]/bk[i][M-1];
    qsort(q,nq,sizeof*q,mk_up);
    printf("seed %d end: index %.0f->%.0f P/B 5%% %.2f median %.2f 90%% %.2f prime end %.0f book<1.00: ",base+s*77,idx[0]/100,idx[M-1]/100,q[nq/20],q[nq/2],q[nq*9/10],rt[M-1]);
    int lb=0;
   
    for(int i=0;i<G.n;i++) lb+=bk[i][M-1]<100;
    printf("%d\n",lb);
 
    for(int m=12;m+12<M;m++){ double mk=0;int k0=0;
   
    for(int i=0;i<G.n;i++) if(pr[i][m]>0&&pr[i][m+1]>0){double x=log(pr[i][m+1]/pr[i][m]);mk+=x;k0++;} mk/=k0;
    mc+=mk*mk;
   
    for(int i=0;i<G.n;i++){ if(pr[i][m]<=0||pr[i][m+12]<=0)continue;
    double pb=pr[i][m]/bk[i][m],x=log(pr[i][m+1]/pr[i][m]),y=log(pr[i][m]/pr[i][m-1]);
    msd+=(x-mk)*(x-mk);
    mn++;
    sx+=x;sy+=y;sxx+=x*x;syy+=y*y;sxy+=x*y;nn++;
    double z=log(pr[i][m+12]/pr[i][m]);
    vr+=z*z;
    vn++;
    if(m%8==4)
    for(int k=0;k<7;k++) if(pb>=lo[k]&&pb<lo[k+1]&&nb[k]<40000) b[k][nb[k]++]=pr[i][m+8]/pr[i][m]-1;
    } gn++;
    }
 
    for(int m=0;m<M;m++){ if(rt[m]<rl)rl=rt[m];
    if(rt[m]>rh)rh=rt[m];
    rm+=rt[m]/M/seeds;
   
    for(int k=0;k<7;k++){ if(g[k][m]<gl[k])gl[k]=g[k][m];
    if(g[k][m]>gh[k])gh[k]=g[k][m];
    gm[k]+=g[k][m]/M/seeds;
    if(m){double x=log(g[k][m]/g[k][m-1]);gs[k]+=x*x/(M-1)/seeds;} } } }
 printf("company month spread %.1f%%  market %.1f%%  month-to-month corr %+.2f  12-month variance vs walk %.2f\n",100*sqrt(msd/mn),100*sqrt(mc/gn),(sxy/nn-sx/nn*sy/nn)/sqrt((sxx/nn-sx/nn*sx/nn)*(syy/nn-sy/nn*sy/nn)),(vr/vn)/(12*sxx/nn));

    for(int k=0;k<7;k++) if(nb[k]>5){ qsort(b[k],nb[k],sizeof(double),mk_up);
    int w=0;
    double me=0;
   
    for(int i=0;i<nb[k];i++){w+=b[k][i]>0;me+=b[k][i]/nb[k];} if(k<2){lw+=w;ln+=nb[k];cheapup=100*lw/ln;}
    printf("P/B %.1f-%.1f n %5d  8 months: median %+5.1f%% mean %+5.1f%% rose %d%%\n",lo[k],lo[k+1],nb[k],100*b[k][nb[k]/2],100*me,100*w/nb[k]);
    }

    for(int k=0;k<7;k++) printf("%-11s mean %.0f low %.0f high %.0f month %.1f%%\n",dsr_kind[k].name,gm[k],gl[k],gh[k],100*sqrt(gs[k]));
    printf("under book: %d%% rose in 8 months\n", cheapup); printf("cheap stocks %s\n", ln < 100 ? "TOO FEW TO JUDGE" : cheapup <= 65 ? "do not rise by themselves" : "RISE TOO OFTEN");
    printf("prime mean %.0f range %.0f-%.0f\n",rm,rl,rh);
    return 0;
    }
