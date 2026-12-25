#include "tide_game.h"
#include "tide_font.h"

// 240 x 320 native RGB565. All brush coordinates are clipped.
enum { SW=240, SH=320 };
_Static_assert(TOP*2+H*SCALE==SH && W*SCALE==SW, "map must fit the display");
typedef uint16_t Ink;
static Ink frame[SW*SH];
static int tick;
#define C(x) (Ink)((((0x##x)>>19)&31)*2048 + (((0x##x)>>10)&63)*32 + (((0x##x)>>3)&31))
#define DEEP C(102c34)
#define MILK C(fff6dc)
#define WHITE C(fffdf1)
#define CORAL C(f86646)
#define GOLD C(ffbe42)
#define TEAL C(147b78)
static int imin(int a,int b) {return a<b?a:b;}
static int imax(int a,int b) {return a>b?a:b;}
static int ab(int a) {return a<0?-a:a;}
static int tri(int a,int b){return ab(a%(2*b)-b);}
static Ink mix(Ink a,Ink b,int t) {
    unsigned x=(a|((uint32_t)a<<16))&0x07e0f81fu;
    unsigned y=(b|((uint32_t)b<<16))&0x07e0f81fu;
    unsigned z=((x*(32-t)+y*t)>>5)&0x07e0f81fu;
    return (Ink)(z|(z>>16));
}
static inline void p(int x,int y,Ink c) {
    if ((unsigned)x<SW && (unsigned)y<SH) frame[y*SW+x]=c;
}
static void h(int x,int y,int w,Ink c) {
    if ((unsigned)y>=SH) return;
    int e=imin(x+w,SW);
    for (int i=imax(x,0);i<e;i++) frame[y*SW+i]=c;
}
static void box(int x,int y,int w,int d,Ink c) {
    for(int j=0;j<d;j++) h(x,y+j,w,c);
}
static void pill(int x,int y,int w,int d,int r,Ink c) {
    for(int j=0;j<d;j++){
        int z=imax(0,r-imin(j,d-1-j)), b=0;
        while((r-b)*(r-b)+z*z>r*r) b++;
        h(x+b,y+j,w-2*b,c);
    }
}
static void line(int x,int y,int a,int b,Ink c) {
    int n=imax(1,imax(ab(a-x),ab(b-y)));
    for(int i=0;i<=n;i++) p(x+(a-x)*i/n,y+(b-y)*i/n,c);
}
static void oval(int x,int y,int w,int d,Ink c){
    int t=0;
    for(int j=d;j>=0;j--){
        while ((t+1)*(t+1)*d*d+j*j*w*w<=w*w*d*d && t<w) t++;
        h(x-t,y-j,t*2+1,c);
        h(x-t,y+j,t*2+1,c);
    }
}
static void star(int x,int y,int r,Ink c) {
    h(x-r,y,2*r+1,c); box(x,y-r,1,r*2+1,c);
    if (r>3) box(x-1,y-1,3,3,c);
}

// The bundled 4bpp glyphs are sorted by code point and checked by host tests.
static const TideGlyph *next_glyph(const char **s) {
    const unsigned char *b=(const unsigned char*)*s;
    unsigned cp=*b++;
    if(cp>=224 && cp<240) {
        cp=(cp&15)*4096+(b[0]&63)*64+(b[1]&63);b+=2;
    } else if(cp>=192 && cp<224){cp=(cp&31)*64+(*b++&63);}
    *s=(const char*)b;
    int l=0,r=(int)tide_glyph_count-1;
    while(l<=r){
        int m=(l+r)/2;
        if(tide_glyphs[m].code==cp)return tide_glyphs+m;
        if(tide_glyphs[m].code<cp)l=m+1;else r=m-1;
    }
    return tide_glyphs+('?' - ' ');
}
static int width(const char *s){
    int n=0;
    while(*s)n+=next_glyph(&s)->advance;
    return n;
}
static int text(int x,int y,const char *s,Ink c){
    while(*s){
        const TideGlyph *g=next_glyph(&s);
        for(int j=0;j<16;j++){
            if((unsigned)(y+j)>=SH)continue;
            for(int i=0;i<16;i++){
                int a=g->data[j*8+i/2];
                a=i%2?a&15:a>>4;
                if(!a || (unsigned)(x+i)>=SW)continue;
                Ink *dst=&frame[(y+j)*SW+x+i];
                *dst=a==15?c:mix(*dst,c,a*2);
            }
        }
        x+=g->advance;
    }
    return x;
}
static void mid(int x,int y,const char *s,Ink c){text(x-width(s)/2,y,s,c);}
static int number(int x,int y,uint32_t n,Ink c){
    char buf[12]={0}; int j=10;
    do {buf[j--]='0'+n%10;n/=10;}while(n);
    return text(x,y,buf+j+1,c);
}

#define MUTED C(91c9bb)
#define SUN C(ffda84)
#define BLUE C(42bcde)

static const Ink banner[K+1]={DEEP,C(f14b3e),C(2486f5),C(ffae20),C(b75cdd),C(04b592),C(ff759c)};
static const char *const name[K+1]={"Wild","Ash","Bay","Sol","Iris","Elm","Fay"};
static const char *const views[]={"Map","Realm","Wild","Zoom","Life"};
static const char *const actions[]={"Rain","Forest","Volcano","Flood","Wildfire","New Realm",
    "History","Then & Now","New World","Controls","Back","Follow a Life","World News","Kingdoms"};
static const char *const invalid_spot="Try another spot";
static const char *const no_realm="Need open land and a slot";
static int px(int i){return (i%W)*SCALE+2;}
static int py(int i){return (i/W)*SCALE+TOP+2;}
static int noise(int i) {
    uint32_t k=0x96b6753u+(uint32_t)i*0x9e3779b1u;
    k^=k>>16; k*=0x7feb352du;
    return (int)(k>>16);
}

// Contours are sampled between tile centres. Small fixed offsets break up
// terraces without jitter when simulation time is stopped.
static Ink shades[256];
static void gradient(int start,int end,Ink a,Ink b) {
    for(int i=start;i<=end;i++)shades[i]=mix(a,b,(i-start)*32/(end-start));
}
static void base(const TideWorld *w,int margin) {
    if(!shades[0]){
        gradient(0,45,C(0f4265),C(166c91));
        gradient(46,70,C(147e9d),C(23aabc));
        gradient(71,82,C(49c9be),C(83dec6));
        gradient(83,87,C(b0ebcd),C(e6ffdc));
        gradient(88,91,C(d79953),C(edc074));
        gradient(92,99,C(ffe6a2),C(e1d77b));
        gradient(100,131,C(c5d974),C(97cd68));
        gradient(132,161,C(95c86a),C(62ac64));
        gradient(162,189,C(75ad70),C(82a07a));
        gradient(190,228,C(96a687),C(a7b8a4));
        gradient(229,255,C(bfcfbc),C(f5f2d8));
    }
    static const int jitter[16]={-1,1,-2,0,1,0,2,-1,0,-1,0,1,2,0,-1,0};
    int row[W+1];
    for(int y=-margin;y<H*SCALE+margin;y++){
        if(y<0 || y>=H*SCALE){
            // Beyond the playable grid, slope the coast into open water.
            // Do this before drawing settlements, ships and lighting.
            int d=y<0?-y:y-H*SCALE+1;
            int edge=y<0?0:H-1;
            for(int x=0;x<W;x++){
                int z=w->height[at(x,edge)];
                row[x]=imax(0,5*z-d*(z+32)*5/TOP);
            }
        }else{
            int y0=imax(0,y-2)/5, y1=imin(H-1,y0+1), t=imax(0,y-2)%5;
            for(int x=0;x<W;x++)
                row[x]=(5-t)*w->height[at(x,y0)]+t*w->height[at(x,y1)];
        }
        row[W]=row[W-1];
        Ink *scan=frame+(TOP+y)*SW;
        scan[0]=scan[1]=shades[row[0]/5];
        for(int k=0;k<W;k++) {
            int v=row[k]*5, rise=row[k+1]-row[k];
            for(int j=0;j<5;j++,v+=rise) {
                int x=5*k+2+j;
                if (x>=SW) break;
                int z=(v+12)/25;
                if(z>=70 && z<180) z+=jitter[(unsigned)(x+3*y)&15];
                scan[x]=shades[z];
            }
        }
    }
    // Gentle wavelets and small glints. Their motion never consumes world RNG.
    // Keep the original glints on the map and give each extra row its own
    // wave pattern. The two extra strips continue below and wrap above.
    int extra=margin/SCALE*W;
    for(int i=0;i<N+2*extra;i++){
        int shore=i<N?i:(i<N+extra?N-W:0)+i%W;
        if(tile(w,shore)!=SEA || w->height[shore]>=77)continue;
        int a=noise(i), f=tri(a+tick/2,18), x=px(i)+f/5-2;
        int y=py(i)+(a%3)-1;
        if(i>=N+extra)y-=SH;
        if((a&7) || x<2 || x>=SW-3)continue;
        Ink col=frame[y*SW+x];
        h(x-1,y,2+a%3,mix(col,C(bdfdef),1+f*2/3));
        if(f>=15 && a%5==0)star(x,y,1,C(c6f9e1));
    }
}

static void pine(int x,int y,int t) {
    Ink shade=t?C(185e4c):C(277952), leaf=t?C(248052):C(419752);
    h(x-1,y,5,C(568e51)); p(x,y,C(5f553d));
    h(x-2,y-1,5,shade); h(x-1,y-2,3,shade); h(x-1,y-3,3,shade);
    h(x-2,y-2,3,leaf); h(x-1,y-3,2,leaf);
    p(x,y-4,C(9bc657)); p(x-1,y-3,C(88bd5a));
}

static void mountain(int x,int y,int v,int size) {
    int shade=v?0:1;
    for(int k=0;k<size;k++){
        int l=(size-k)*3/4, r=(size-k+1)*2/3;
        int a=x-l+(k%3==1),b=x+r, edge=x-1+k*2/size;
        h(a,y-k,b-a+1,C(556d70));
        h(a+1,y-k,edge-a,C(9da290));
        h(edge+1,y-k,b-edge-1,C(748181));
        if(k>=size-3 || (k==size-4 && shade)) {
            h(a,y-k,b-a+1,C(bcd2d0));
            h(a,y-k,edge-a+1,WHITE);
        } else if(k>1) p(a+1,y-k,C(d7c7a4));
    }
    p(x,y-size,WHITE); p(x-2,y-size+3,WHITE);
}

static void stream(const TideWorld *w,int i,int x,int y) {
    const int dirs[]={-W,1,W,-1,W+1,W-1,-W+1,-W-1};
    if(i%W>0 && i%W<W-1 && i>=W && i<N-W){
        for(int a=0;a<4;a++){
            int j=dirs[a], k=dirs[(a+1)%4];
            if(tile(w,i+j)==RIVER && tile(w,i+k)==RIVER && tile(w,i+j+k)==RIVER)
                box(x+((j==1 || k==1)?0:-2),y+((j==W || k==W)?0:-2),3,3,BLUE);
        }
    }
    for(int a=0;a<8;a++){
        int j=i+dirs[a];
        if(j<0 || j>=N || ab(j%W-i%W)>1)continue;
        if(tile(w,j)!=RIVER && tile(w,j)!=SEA)continue;
        if(a>=4 && (tile(w,j)==SEA || tile(w,at(i%W,j/W))==RIVER ||
                     tile(w,at(j%W,i/W))==RIVER))continue;
        int bx=(x+px(j))/2, by=(y+py(j))/2;
        int dx=a>=4 || a%2==0,dy=!dx;
        line(x+dx,y+dy,bx+dx,by+dy,C(158bb1));
        line(x-dx,y-dy,bx-dx,by-dy,C(5acbd5));
        line(x,y,bx,by,BLUE);
    }
    oval(x,y,1,1,BLUE);
    if(tri(i+tick/3,6)==1)p(x,y,C(b0f3d2));
}

static void flame(int x,int y,int a) {
    int f=tri(tick+a,3);
    oval(x,y,3,2,C(7e4431));
    oval(x,y-1,2,2,C(ee492d)); box(x-1,y-2-f,2,3+f,C(ff7233));
    h(x-1,y,3,C(ffac23));box(x,y-f,1,f+1,C(fff48c));
    p(x+1,y-4-f,SUN);
}

static void land(const TideWorld *w,int mode){
    for(int i=0;i<N;i++){
        int t=tile(w,i), x=px(i),y=py(i), a=noise(i);
        switch(t){
        case DRY:
            box(x-2,y-2,5,5,(a&1)?C(dbaa5b):C(e8bd68));
            h(x-1,y+(i%3)-1,2,C(fde195));
            break;
        case ASH:
            box(x-2,y-2,5,5,(a&1)?C(826c5e):C(956f53)); p(x,y,C(b69269));
            break;
        case FOREST:
            if(mode!=REALM || !owner(w,i))oval(x,y,3,3,(a&1)?C(6da94e):C(5eab4e));
            break;
        case FARM:
            if(mode!=WILD){
                box(x-2,y-2,5,5,C(aeaa42));
                for(int j=0;j<5;j+=2) h(x-2,y-2+j,4,a&1?C(ffe07a):C(efc047));
            }
            break;
        case LAVA:
            box(x-2,y-2,5,5,C(8b3b37)); h(x-2,y,5,C(f47424));
            p(x+(a%3)-1,y-1,C(ffcb42));
            break;
        case PLAIN:
            if(a%7==0 && w->height[i]>99) {
                p(x,y-1,C(77b557)); h(x+1,y,2,C(d3e982));
            }
            break;
        }
    }
    for(int i=0;i<N;i++){
        int t=tile(w,i), x=px(i),y=py(i),a=noise(i);
        if(t==FOREST && (mode!=REALM || !owner(w,i))){
            if(a%4==0)pine(x-2,y-1,1);
            pine(x+(a%3)-1,y+1+(a%2),a%3);
        }
        if(t==MOUNTAIN && (a%3 || i<W || tile(w,i-W)!=MOUNTAIN))
            mountain(x+(a%3)-1,y+2,a%2,5+(a%3)+2*(w->height[i]>213));
        if(t==FIRE)flame(x,y+2,a);
        if(t==VOLCANO){
            for(int k=0;k<8;k++){
                h(x-8+k,y+2-k,17-2*k,C(533946));
                h(x-7+k,y+2-k,7-k,C(99604a));
                p(x-1-k%3,y+2-k,C(f7652b));
            }
            h(x-3,y-5,7,C(f64328)); h(x-2,y-5,4,SUN);
            for(int j=0;j<3;j++){
                int f=(tick/2+j*4)%12;
                oval(x+f/4,y-7-f,2+f/5,1+f/5,f<4?C(a56d66):C(968982));
            }
        }
    }
    for(int i=0;i<N;i++)if(tile(w,i)==RIVER)stream(w,i,px(i),py(i));
}

// Tint the whole territory with strong borders, preserving hills and farms.
// The political layer accentuates the fill and labels each surviving capital.
static void borders(const TideWorld *w,int mode) {
    for(int i=0;i<N;i++){
        int id=owner(w,i);
        if(!id)continue;
        int x=px(i)-2,y=py(i)-2;
        Ink c=banner[id];
        int amount=mode==REALM?26:9;
        if(tile(w,i)==RIVER)amount=3;
        for(int dy=0;dy<5;dy++){
            Ink *q=frame+(y+dy)*SW+x;
            for(int dx=0;dx<5;dx++)q[dx]=mix(q[dx],c,amount);
        }
        Ink edge=mix(c,DEEP,mode==REALM?15:5);
        if(i%W==0 || owner(w,i-1)!=id)box(x,y,1,5,edge);
        if(i%W==W-1 || owner(w,i+1)!=id)box(x+4,y,1,5,edge);
        if(i<W || owner(w,i-W)!=id)h(x,y,5,edge);
        if(i+W>=N || owner(w,i+W)!=id)h(x,y+4,5,edge);
    }
}

static void fort(int x,int y,int id,int size,bool capital) {
    Ink c=banner[id];
    Ink dark=C(472f2e);
    int s=size==2?6:size?4:3;
    oval(x+1,y+2,s+1,2,C(545840));
    if(size){
        box(x-s,y-4,2*s+1,7,dark);
        box(x-s+1,y-3,2*s-1,5,C(fbd797));
        box(x-s,y-5,2*s+1,2,mix(c,dark,12));
        for(int j=-s;j<=s;j+=s*2){
            box(x+j-1,y-6,3,8,dark);
            box(x+j-1,y-5,2,6,C(fff3c9));
            h(x+j-2,y-6,5,dark); h(x+j-1,y-7,3,c);p(x+j,y-8,dark);
            p(x+j,y-4,dark);
        }
    }
    box(x-3,y-3,7,6,dark); box(x-2,y-2,5,4,C(fff6ce));
    box(x,y,2,3,dark);
    for(int a=0;a<5;a++){
        h(x-4+a,y-2-a,9-2*a,dark);
        if(a<4)h(x-3+a,y-2-a,7-2*a,c);
    }
    p(x-2,y-3,SUN);
    if(capital){
        int f=tri(tick/2+id,2)/2;
        box(x,y-16,1,11,DEEP);
        box(x+1,y-16,8,6,DEEP);
        box(x+1,y-15,7,4,c);box(x+1,y-15,2,4,mix(c,WHITE,10));
        box(x+8,y-15+f,2,4,DEEP);
        box(x+7,y-15+f,2,3,c);
        p(x,y-17,SUN);p(x+4,y-14,WHITE);
    }
}

static void trails(const TideWorld *w) {
    // Join each settlement to its nearest predecessor in map order.
    int towns[96], total=0;
    for(int i=0;i<N && total<96;i++){
        if(tile(w,i)!=VILLAGE && tile(w,i)!=CITY)continue;
        int a=-1, dist=195;
        for(int k=0;k<total;k++){
            int b=towns[k], dx=i%W-b%W, dy=i/W-b/W;
            int d=dx*dx+dy*dy;
            if(owner(w,i)==owner(w,b) && d<dist){ a=b; dist=d; }
        }
        towns[total++]=i;
        if(a<0)continue;
        int dx=px(a)-px(i),dy=py(a)-py(i),n=imax(ab(dx),ab(dy));
        bool ok=true;
        for(int j=1;j<n;j+=2){
            int k=at((px(i)+dx*j/n)/5,(py(i)-TOP+dy*j/n)/5);
            if(tile(w,k)!=RIVER && owner(w,k)!=owner(w,i)){ok=false;break;}
        }
        if(!ok)continue;
        for(int j=0;j<n;j++){
            int x=px(i)+dx*j/n,y=py(i)+dy*j/n;
            p(x,y+1,C(b29759)); p(x,y,C(f9dd93));
        }
    }
}

// Tiny people have an outlined head, two feet, a coloured tunic and a
// separate arm. The animation clock is simulation time, never draw count.
enum { EMPTY_HAND, SHEAF, PLANK, HAMMER, SPEAR };
static void person(int x,int y,int id,int dir,int step,int job,bool swing){
    const Ink edge=C(302f38), skin=C(ffcb88), linen=C(fff2cd), shirt=banner[id];
    int f=(step/2)%4, bob=(f&1)?1:0;
    oval(x,y+1,3,1,C(52614c));
    if(job==HAMMER || swing){f=0;bob=swing?1:0;}
    int step_out=(f==2);
    box(x-1-step_out,y-2,1,3-bob,edge);
    box(x+1+step_out,y-2,1,3-(f==3),edge);
    p(x+2+step_out,y-(f==3),edge);
    p(x-2-step_out,y-bob,edge);
    y-=2+bob;
    box(x-2,y-4,5,4,edge);
    box(x-1,y-4,3,3,shirt);p(x-1,y-3,mix(shirt,WHITE,14));
    p(x+2*dir,y-2,skin);p(x-2*dir,y-2,skin);
    // Head, hair, eye and hat.
    box(x-2,y-9,5,5,edge);
    box(x-1,y-7,3,3,skin);
    p(x+dir,y-6,edge);p(x+dir*2,y-5,skin);
    p(x-2*dir,y-5,C(774534));p(x-2*dir,y-6,C(774534));
    if(job==SPEAR){
        h(x-1,y-10,3,edge);h(x-2,y-9,5,C(c6dbde));h(x-1,y-9,2,WHITE);
        h(x-2,y-8,5,C(657486));h(x-1,y-11,2,shirt);p(x-2,y-12,shirt);
        int sx=x+dir*3,tip=sx+dir*(swing?4:2),ty=y-(swing?5:11);
        line(sx,y-1,tip,ty,edge);
        line(sx+dir,y-2,tip+dir,ty,C(b5cadd));
        line(sx+dir,y-4,tip,ty,WHITE);
        h(sx-1,y-3,3,GOLD);
        int shield=x-dir*2;
        oval(shield,y-3,2,3,edge);
        oval(shield,y-3,1,2,shirt);p(shield,y-3,linen);
    }else{
        h(x-1,y-10,3,edge);h(x-1,y-9,3,SUN);h(x-3,y-8,7,edge);
        h(x-2,y-8,5,linen);
        if(job==PLANK || job==SHEAF){
            int a=x-dir*3;
            box(a-1,y-6,3,5,edge);
            box(a-1,y-6,2,4,job==SHEAF?GOLD:C(b06a36));
            h(a-1,y-5,2,SUN);p(a-1,y-6,WHITE);
            if(job==PLANK){h(x-4,y-3,9,edge);h(x-3,y-4,7,C(f7bd75));}
        }else if(job==HAMMER){
            int sx=x+3*dir;
            static const int swing_x[8]={0,0,1,3,5,5,3,1}, swing_y[8]={10,10,9,7,4,4,6,9};
            int tip=sx+swing_x[step%8]*dir,ty=y-swing_y[step%8];
            line(sx,y-2,tip,ty,C(603925));box(tip-2,ty-1,5,3,edge);h(tip-1,ty-1,3,WHITE);
            if(step%8==4)star(tip+dir,ty+1,2,SUN);
        }
    }
}

// Progress is in [0, span]. Interpolate on the same land path the
// simulation checked. Small wooden crossings make river steps legible.
static void travel(const uint16_t *path,int n,int phase,int span,int *x,int *y,int *dir){
    int u=imin(phase,span)*(n-1),k=imin(u/span,n-1),j=imin(k+1,n-1);
    int a=path[k],b=path[j];
    *x=px(a)+(px(b)-px(a))*(u%span)/span;
    *y=py(a)+(py(b)-py(a))*(u%span)/span;
    *dir=px(b)<px(a)?-1:1;
}

static void bridge(const TideWorld *w,const uint16_t *path,int n){
    for(int j=1;j+1<n;j++)if(tile(w,path[j])==RIVER){
        int x=px(path[j]),y=py(path[j]);
        if(py(path[j+1])==py(path[j-1])){
            box(x-3,y-2,7,5,C(704135));
            for(int d=-3;d<=3;d+=2)box(x+d,y-1,1,3,SUN);
        }else{
            box(x-2,y-3,5,7,C(704135));
            for(int d=-3;d<=3;d+=2)h(x-1,y+d,3,SUN);
        }
    }
}

static void errands(const TideWorld *w,int moment,int sub){
    uint16_t path[PATH_CAP];
    int total=0;
    for(int i=0;i<N && total<28;i++){
        int id=owner(w,i),t=tile(w,i);
        if(!id || (t!=VILLAGE && t!=CITY))continue;
        const Activity *a=&w->jobs[id-1];
        if(a->work && a->site==i)continue;
        if(w->log[0].pos==i && w->year==w->log[0].year &&
           (w->log[0].type==CAPITAL || w->log[0].type==NEW_TOWN))continue;
        int offset=noise(i)%80, time=moment+offset;
        int f=time%80,progress=f<35?f:f<43?35:imax(0,78-f);
        if(progress<7)continue;
        int site=work_place(w,id,i,(w->year+((unsigned)offset+sub)/10)/8);
        if(site<0)continue;
        int n=walk_path(w,id,i,site,path);
        if(n<3 || n>11)continue;
        ++total;
        bridge(w,path,n);
        int x,y,dir;
        travel(path,n,progress,35,&x,&y,&dir);
        if(f>=43)dir=-dir;
        int cargo=tile(w,site)==FOREST?PLANK:SHEAF;
        if(ab(x-px(i))<6 && y-py(i)>-12 && y-py(i)<7)continue;
        person(x,y+5,id,dir,time,f<38?EMPTY_HAND:cargo,false);
    }
}

static void build_site(const TideWorld *w,int id,int sub){
    const Activity *a=&w->jobs[id-1];
    if(!a->work)return;
    const int unit=(a->work-1)*10+sub;
    int x=px(a->site),y=py(a->site);
    bool upgrade=tile(w,a->site)==VILLAGE;
    uint16_t path[PATH_CAP];
    int n=walk_path(w,id,a->source,a->site,path);
    if(n<2)return;
    bridge(w,path,n);
    // Survey stakes, dug foundation, timber frame, plaster and roof tiles.
    int d=upgrade?6:5;
    Ink timber=C(744027);
    oval(x,y+1,d+2,3,C(b58749));
    box(x-d,y-2,d*2+1,5,C(875432));
    box(x-d+1,y-1,d*2-1,3,C(e3b677));
    for(int j=-1;j<=1;j+=2){
        int post=x+d*j;
        box(post,y-4,1,7,timber);p(post,y-4,SUN);
        if(unit>=18){
            box(post,y-8,2,10,timber);box(post,y-8,1,8,SUN);
            line(post,y-8,x,y-11,timber);
            if(unit<39)line(post,y-7,x,y+1,timber);
        }
    }
    if(unit>=11)h(x-d,y+1,2*d+1,C(b7b4a0));
    if(unit>=18)h(x-d,y-6,2*d+1,timber);
    if(unit>=29){
        int rows=imin(6,1+(unit-29)/2);
        box(x-d+1,y+1-rows,2*d-1,rows,MILK);
        box(x-1,y+1-imin(rows,4),2,imin(rows,4),timber);
        if(rows>=4){p(x-3,y-3,DEEP);p(x+3,y-3,DEEP);}
    }
    if(unit>=42){
        int rows=imin(6,1+(unit-42)/2);
        for(int j=0;j<rows;j++){
            h(x-d+j,y-5-j,2*(d-j)+1,timber);
            if(d>j)h(x-d+j+1,y-5-j,2*(d-j)-1,banner[id]);
        }
    }
    if(unit>=54)star(x+d-1,y-9,2,WHITE);
    int bx,by,dir;
    travel(path,n,imin(20,unit),20,&bx,&by,&dir);
    if(unit<20)person(bx,by+3,id,dir,unit,PLANK,false);
    else{
        int side=px(a->source)>x?1:-1;
        if(x<12)side=1;
        if(x>227)side=-1;
        person(x+side*(d+5),y+5,id,-side,unit,HAMMER,false);
        if(unit>=32 && unit<50){
            travel(path,n,unit-32,18,&bx,&by,&dir);
            person(bx,by+3,id,dir,unit,PLANK,false);
        }
    }
    // A small pennant marks an upgrade while the old capital is scaffolded.
    if(a->site==w->nation[id].capital){
        box(x,y-17,1,7,DEEP);box(x+1,y-17,6,4,banner[id]);h(x+1,y-17,6,WHITE);
    }
}

static int siege_town(const TideWorld *w,int target,int id){
    int best=-1,distance=20;
    for(int y=target/W-4;y<=target/W+4;y++)for(int x=target%W-4;x<=target%W+4;x++){
        if(!valid(x,y))continue;
        int j=at(x,y),u=x-target%W,v=y-target/W;
        if(owner(w,j)!=id || (tile(w,j)!=CITY && tile(w,j)!=VILLAGE))continue;
        if(u*u+v*v<distance){best=j;distance=u*u+v*v;}
    }
    return best;
}
static void standard_at(int x,int y,int id,int dir,int f){
    box(x,y-17,1,17,DEEP);p(x,y-18,SUN);
    for(int j=1;j<=8;j++){
        int y0=y-17+tri(f/3+j/3,2);
        box(x-j*dir,y0,1,6,DEEP);
        box(x-j*dir,y0+1,1,4,banner[id]);
        if(j==3 || j==4)p(x-j*dir,y0+2,MILK);
    }
}
static void siege(const TideWorld *w,int pos,int id,int dir,int x,int y,int f){
    // A two-wheel engine draws up behind the front and lobs burning shot.
    int tx=px(pos),ty=py(pos)-7,u=f%15;
    int bx=x-dir*29,by=y-7;
    box(bx-6,by-2,13,4,C(452b26));h(bx-5,by-2,11,C(e19a48));
    for(int i=-1;i<=1;i+=2){
        oval(bx+4*i,by+1,2,2,C(3b2b30));p(bx+4*i,by+1,GOLD);
        line(bx+3*i,by-2,bx,by-7,C(683e25));
    }
    int arm=bx+dir*(u<4?2:2-(u-4));
    line(bx,by-3,arm,by-10,C(3f2523));h(arm-1,by-11,3,banner[id]);
    int ax=bx+(tx-bx)*u/14,ay=by-11+(ty-by+11)*u/14-u*(14-u)/3;
    oval(ax,ay,2,2,C(782710));oval(ax,ay,1,1,C(ff8a35));p(ax,ay,MILK);
    if(u>10){flame(tx,ty+3,u);star(tx-4,ty-2,2,SUN);}
    (void)w;
}

static void skirmish(const TideWorld *w,int id,int sub){
    const Nation *n=&w->nation[id];
    const Activity *a=&w->jobs[id-1];
    if(!a->march || !n->foe)return;
    int foe=n->foe,target=n->target;
    int f=(a->march-1)*10+sub;
    int left=px(a->muster)<=px(a->guard)?1:-1;
    int x=px(target),y=py(target);
    int clash=f>=30 && f<60,hit=(f+2)%10;
    int town=siege_town(w,target,foe);
    if(town>=0 && clash)siege(w,town,id,left,x,y,f);
    for(int side=0;side<2;side++){
        uint16_t path[PATH_CAP];
        int team=side?foe:id,from=side?a->guard:a->muster;
        int count=walk_path(w,team,from,target,path);
        if(!count)continue;
        bridge(w,path,count);
        int dir=side?-left:left;
        // Two files assemble behind each standard. On a repulse the
        // defenders hold their ground as the attackers break formation.
        int rows=team && w->nation[team].area>=60?3:2;
        for(int file=0;file<2;file++)for(int rank=rows-1;rank>=0;rank--){
            int t=f<30?imax(0,f-rank*3-file*2):f<60?30:
                side?30:imax(0,30-(f-60)*2-rank);
            int bx,by,facing;
            travel(path,count,t,30,&bx,&by,&facing);
            int beat=(hit+5*side+rank*3)%10;
            bool stab=clash && beat<4;
            int extra=rank*9+file*2;
            bx-=dir*((6-(stab?2:0))*t/30+extra);
            by+=file*12-2+rank*2;
            if(clash && beat==6)bx-=dir*2;
            if(!file && rank==rows-1)standard_at(bx-dir*3,by-7,team,dir,f);
            person(bx,by,team,f>=60 && !side?-dir:dir,f+rank*3+file,SPEAR,stab);
            if(!side && f>=60)h(bx+dir*3,by,3,C(d9bd84));
        }
    }
    if(clash){
        // Alternating volleys, travelling between rear lines in a shallow arc.
        int aim=(f/10)%2?1:-1, u=f%10;
        int ax=x+aim*(u*3-14),ay=y-9-u*(9-u)/2;
        line(ax-3*aim,ay+(u<5?2:-2),ax,ay,C(693521));
        p(ax,ay,WHITE);
        if(hit==2 || hit==7)star(x,y-4,3,WHITE);
        else if(hit==3 || hit==8){star(x+2,y-7,1,SUN);star(x-3,y-6,1,GOLD);}
        int phase=(f-30)%12;
        h(x-phase/3,y+3,phase/3+2,C(e2bb86));
    }
}

static void activity(const TideWorld *w,int sub){
    int moment=(int)(w->year%80000u)*10+sub;
    errands(w,moment,sub);
    for(int i=1;i<=K;i++)build_site(w,i,sub);
    for(int i=1;i<=K;i++)skirmish(w,i,sub);
}

static void magnify(int left,int top,int zoom,int margin){
    // Expand away from the fixed row, so no unread source row is overwritten.
    // Keep the original pixel grid through HUD toggles, including the partial
    // rows at either end of a 3x view. Only one line of scratch space is needed.
    int first=-((margin+zoom-1)/zoom),last=(H*SCALE+margin-1)/zoom;
    int split=top/(zoom-1);
    Ink scan[SW/2];
    for(int i=first;i<=last;i++){
        int row=i<split?i:last-(i-split);
        __builtin_memcpy(scan,frame+(TOP+top+row)*SW+left,SW/zoom*sizeof(Ink));
        int start=imax(TOP-margin,TOP+row*zoom);
        int end=imin(SH-TOP+margin,TOP+(row+1)*zoom);
        Ink *out=frame+start*SW;
        for(int x=0;x<SW/zoom;x++){
            out[x*zoom]=out[x*zoom+1]=scan[x];
            if(zoom==3)out[x*zoom+2]=scan[x];
        }
        for(int y=start+1;y<end;y++)__builtin_memcpy(frame+y*SW,out,SW*sizeof(Ink));
    }
}

#include "tide_ports.inc"
#include "tide_cast.inc"
#include "tide_weather.inc"

#ifdef __wasm__
const uint16_t *portrait_image(const Resident *r){
    static Ink icon[16*16];
    static Ink original[16*16];
    for(int j=0;j<16;j++)__builtin_memcpy(original+16*j,frame+j*SW,32);
    box(0,0,16,16,C(1f4d50));
    portrait(0,0,r,1);
    for(int j=0;j<16;j++){
        __builtin_memcpy(icon+16*j,frame+j*SW,32);
        __builtin_memcpy(frame+j*SW,original+16*j,32);
    }
    return icon;
}
#endif

static void cities(const TideWorld *w,int mode,unsigned part,const TideGame *g){
    int labelid[K];
    int labelx[K],labely[K],placed=0;
    borders(w,mode);
    if(mode==GEO)trails(w);
    for(int i=0;i<N;i++){
        int x=px(i),y=py(i),id=owner(w,i),t=tile(w,i);
        if(t==RUIN){
            h(x-2,y+1,6,C(704c3f));
            box(x-2,y-1,2,2,C(9d7955)); box(x+2,y-3,1,4,C(79584b));
        }
        if((t==VILLAGE || t==CITY) && id && i!=w->nation[id].capital){
            if(mode==GEO && w->jobs[id-1].work && w->jobs[id-1].site==i)continue;
            if(mode==GEO)era_fort(w,x,y,id,t==CITY,false);
            else {oval(x,y,2,2,DEEP); oval(x,y,1,1,MILK);}
        }
    }
    for(int id=1;id<=K;id++){
        const Nation *n=&w->nation[id];
        if(mode!=REALM || !n->area || !n->foe || n->target>=N)continue;
        int x=px(n->target), y=py(n->target);
        oval(x,y,6,6,C(812d28));
        for(int j=-1;j<=1;j+=2){
            line(x+4*j,y-4,x-3*j,y+3,WHITE);
            line(x-4*j,y+1,x-j,y+4,SUN);
        }
        if(tri(tick+id,6)<3)star(x+4,y-3,2,SUN);
    }
    ports_draw(w,mode,part);
    for(int id=1;id<=K;id++){
        const Nation *n=&w->nation[id];
        int i=n->capital;
        if(!n->area || i>=N || owner(w,i)!=id || (tile(w,i)!=CITY && tile(w,i)!=VILLAGE))continue;
        int x=px(i), y=py(i);
        if(mode==REALM){
            if(g->page!=MAP && g->page!=PAST)continue;
            int best=100000;
            for(int j=0;j<N;j++){
                int a=px(j),b=py(j);
                if(a<21 || a>SW-21 || b<TOP+28 || b>270)continue;
                int cost=ab(a-px(i))+ab(b-py(i))+(owner(w,j)==id?0:24);
                if(cost>=best)continue;
                if(g->event_ms && !g->quiet && g->page==MAP && g->focus.type!=BEGIN &&
                    ab(a-px(g->focus.pos))<38 && ab(b-py(g->focus.pos))<27)continue;
                int k;
                for(k=1;k<=K;k++){
                    const Nation *e=&w->nation[k];
                    if(e->area && e->foe && ab(a-px(e->target))<29 && ab(b-py(e->target))<18)break;
                }
                if(k<=K)continue;
                k=0;
                while(k<placed && (ab(a-labelx[k])>=42 || ab(b-labely[k])>=20))++k;
                if(k==placed){best=cost;x=a;y=b;}
                if(!best)break;
            }
            labelid[placed]=id;labelx[placed]=x; labely[placed++]=y;
            if(best>0)line(px(i),py(i),x,y,DEEP);
        } else if(!w->jobs[id-1].work || w->jobs[id-1].site!=i)era_fort(w,x,y,id,tile(w,i)==CITY?2:0,true);
    }
    for(int k=0;k<placed;k++){
        int id=labelid[k],x=labelx[k],y=labely[k];
        pill(x-20,y-9,40,18,4,DEEP);h(x-15,y+8,30,banner[id]);
        mid(x,y-8,name[id],WHITE);
    }
}

static void ring(int x,int y,int r,Ink tint){
    for(int a=0,b=r;a<=b;a++){
        while(a*a+b*b>r*r+r)b--;
        for(int j=-1;j<=1;j+=2)for(int k=-1;k<=1;k+=2){
            p(x+j*a,y+k*b,tint);
            p(x+j*b,y+k*a,tint);
        }
    }
}
static void marker(const Report *r,int mode){
    if(r->type==BEGIN || (mode==WILD && r->type>=NEW_NATION))return;
    int x=px(r->pos),y=py(r->pos), f=tick%16;
    ring(x,y,8+f/2,C(384453));
    ring(x,y,9+f/2,f>11?SUN:WHITE);
}

static void event_text(const Report *r,int x,int y) {
    static const char *const natural[]={"First towns rise","Forests spread","Wildfire spreads","Volcano erupts",
        "A river shifts","Drought spreads","Lowlands flood","New land rises","Rain revives soil"};
    if(r->type<NEW_NATION){text(x,y,natural[r->type],MILK);return;}
    static const char *const verb[]={" is founded"," adds a town"," builds a city"," attacks "," seizes ",
        " leaves "," falls"," starts work"," routs "," holds firm"};
    x=text(x,y,name[r->a],mix(banner[r->a],WHITE,13));
    if(r->type>=ERA_CASTLE){text(x+4,y,era_title(r->type),MILK);return;}
    x=text(x,y,verb[r->type-NEW_NATION],MILK);
    if(r->b && (r->type==WAR || r->type==CONQUEST || r->type==REVOLT || r->type==ADVANCE))
        text(x,y,name[r->b],mix(banner[r->b],WHITE,13));
}

static int date_at(int x,int y,uint32_t value,Ink c) {
    // Leave room for the longest headline even at UINT32_MAX (57 px for the date).
    x=text(x,y,y==2 || value>=10000u?"Y":"Yr ",c);
    if(value>=10000000u)return text(number(x,y,value/1000000u,c),y,"M",c);
    if(value>=100000u)return text(number(x,y,value/1000u,c),y,"K",c);
    return number(x,y,value,c);
}

static void keycap(int x,int y,int key) {
    pill(x,y+1,key==2?25:15,14,3,C(236059));
    if(key==2)text(x+2,y,"OK",SUN);
    else for(int i=0;i<5;i++)h(x+7-i,y+(key?10-i:5+i),2*i+1,SUN);
}

static void follow_card(const TideGame *g);
static void controls(const TideGame *g) {
    if(g->page==MAP){
        keycap(15,302,0);text(32,302,g->view==FOLLOW?"Map":"View",MILK);
        keycap(77,302,1);text(94,302,"Speed",MILK);
        keycap(154,302,2);text(181,302,g->view==FOLLOW?"Bio":"Menu",MILK);
    }else if(g->page==GUIDE)mid(120,302,"Press OK for the menu",SUN);
    else if(g->page==COURTS && !g->world.nation[g->row+1].area)mid(120,302,"Hold OK to go back",MUTED);
    else{
        const char *move=g->page==BOOK?"Read":g->page==PAST||g->page==PAPER?"Flip":
            g->page==TARGET?"Aim":g->page==CHRONICLE?"Log":"Pick";
        const char *press=g->page==BOOK||g->page==COURTS?"Go":g->page==PAST||g->page==PAPER?"Exit":
            g->page==CHRONICLE?"Back":g->page==TARGET?(g->stage==3?"Use":"Next"):"Set";
        keycap(15,302,0);keycap(31,302,1);
        int x=text(47,302,move,MILK)+5;
        keycap(x,302,2);text(x+27,302,press,MILK);
        text(151,302,"Hold OK",MUTED);
        // Return arrow beside the long-press hint.
        h(215,311,10,MUTED);box(224,306,1,6,MUTED);
        line(215,311,218,308,MUTED);line(215,311,218,314,MUTED);
    }
}

static void caption(const TideGame *g,const TideWorld *w) {
    int y=281;
    if(g->page==TARGET){
        const char *const steps[]={"Pick a column","Pick a row","Move left/right","Move up/down"};
        if(g->pos/W>=H-8)y=21;
        pill(7,y-1,226,18,5,DEEP);
        if(g->notice==INVALID)mid(120,y,invalid_spot,SUN);
        else if(g->notice==NO_NEW)mid(120,y,no_realm,SUN);
        else{
            int x=(SW-width(actions[g->cursor])-8-width(steps[g->stage]))/2;
            x=text(x,y,actions[g->cursor],SUN);
            text(x+8,y,steps[g->stage],MILK);
        }
        return;
    }
    if(g->page!=MAP)return;
    if(g->view==FOLLOW){follow_card(g);return;}
    const char *tip=0;
    if(g->save_error)tip="Save failed - memory only";
    else if(g->notice==SAVED)tip="World saved";
    else if(g->paused)tip="Hold UP to resume";
    else if(g->notice==LOOK){
        static const char *const hint[]={"Towns and borders","View each kingdom",
            "Land, water and forests","Auto-follow, 2x zoom"};
        tip=hint[g->view];
    }else if(g->notice==SPEED)tip="Try 1x to watch villagers";
    else if(w->year<7 && g->view==GEO)tip="OK opens the menu";
    if(tip){
        int len=width(tip)+18;
        pill((SW-len)/2,y-1,len,18,5,DEEP);
        mid(120,y,tip,g->save_error?CORAL:SUN);
    }else if(g->view==CLOSE_UP){
        const char *action="Villagers at work";
        int id=owner(w,g->watch);
        for(int j=0;j<LOG_SIZE && j<(int)w->reports;j++){
            const Report *r=&w->log[j];
            if(w->year-r->year>1)break;
            if(r->pos!=g->watch)continue;
            if(r->type==NEW_TOWN || r->type==CAPITAL)action="Work complete";
            if(r->type==ADVANCE || r->type==CONQUEST)action="Territory captured";
            break;
        }
        for(int i=1;i<=K;i++){
            const Activity *a=&w->jobs[i-1];
            if(a->work && a->site==g->watch){
                id=i;action=a->work<3?"Hauling timber":a->work<5?"Building walls":"Laying the roof";
            }
            if(a->march && w->nation[i].target==g->watch){
                id=i;action=a->march<CLASH?"Marching":a->march>=RESOLVE?"Retreating":
                    siege_town(w,g->watch,w->nation[i].foe)>=0?"Laying siege":"Troops clash";
                break;
            }
        }
        int len=width(name[id])+8+width(action);
        int x=(SW-len)/2;
        pill(x-9,y-1,len+18,18,5,DEEP);
        x=text(x,y,name[id],id?mix(banner[id],WHITE,14):MUTED);
        text(x+8,y,action,MILK);
    }else if(g->event_ms && !(g->view==WILD && g->focus.type>=NEW_NATION)){
        const Report *r=&g->focus;
        if(r->pos/W>=H-8)y=21;
        pill(7,y-1,226,18,5,DEEP);
        event_text(r,date_at(16,y,r->year,MUTED)+6,y);
    }
}

static void hud(const TideGame *g,const TideWorld *w){
    box(0,0,SW,20,DEEP);
    box(0,300,SW,20,DEEP);
    date_at(15,2,w->year,SUN);
    static const char *const seasons[]={"Spr","Sum","Fall","Win"};
    int light=wild_light(w,g->part);
    if(light==WILD_NIGHT){
        oval(78,9,4,4,MILK);oval(80,7,3,3,DEEP);
    }else {star(78,9,5,light==WILD_DAY?SUN:CORAL);oval(78,9,3,3,GOLD);}
    text(86,2,seasons[wild_season(w)],MUTED);
    mid(149,2,g->page==PAST ? (g->row ? "Now" : "Then") : views[g->view],MILK);
    if(g->paused || g->page!=MAP){
        box(182,5,4,10,MUTED);box(189,5,4,10,MUTED);
    }else if(g->speed==SLOW)mid(189,2,"1/4",SUN);
    else {
        int s=number(g->speed==2?175:180,2,(uint32_t)tide_rates[g->speed],MUTED);
        text(s,2,"x",MUTED);
    }
    if(g->battery>=0){
        box(205,6,19,9,MUTED);box(224,8,2,5,MUTED);box(206,7,17,7,DEEP);
        box(207,8,imin(g->battery,100)*15/100,5,g->battery<16?CORAL:MUTED);
    } else {
        for(int i=1;i<=K;i++)if(w->nation[i].area)
            box(201+i*4,7,3,6,banner[i]);
    }
    controls(g);
    caption(g,w);
}

static void outline(int x,int y,int w,int d,Ink c){
    h(x,y,w,c);h(x,y+d-1,w,c);
    box(x,y,1,d,c);box(x+w-1,y,1,d,c);
}

static void target(const TideGame *g){
    int x=px(g->pos),y=py(g->pos);
    int l=(x/40)*40,t=TOP+((y-TOP)/40)*40;
    int a=g->stage==0?TOP:t, b=g->stage==0?280:40;
    outline(l,a,40,b,DEEP);
    outline(l+1,a+1,38,b-2,SUN);
    if(g->stage>=2){
        line(l,y,l+39,y,WHITE); line(x,t,x,t+39,WHITE);
        outline(x-3,y-3,7,7,DEEP); outline(x-2,y-2,5,5,SUN);
    }
}

static void panel(int x,int y,int w,int d){
    pill(x+2,y+3,w,d,9,C(0b2026));
    pill(x,y,w,d,9,C(79ae9a));
    pill(x+1,y+1,w-2,d-2,8,DEEP);
}

static void menu(const TideGame *g){
    const char *const help[]={"Soak dry land","Grow a forest","Cover the area in lava","Flood nearby lowlands",
        "Set a forest on fire","Settle unclaimed land","Read the last 12 events","Compare then and now",
        "Generate a new map","Learn the controls","Return to the map",
        "Watch a life unfold","A decade in review","Meet the rulers"};
    panel(7,27,226,266);
    if(g->pointed){
        text(57,40,"Target",SUN);
        int x=number(127,40,g->pos%W+1,MILK);
        x=text(x,40,", ",MUTED);number(x,40,g->pos/W+1,MILK);
    } else mid(120,40,"Living Atlas 2.0",SUN);
    for(int j=0;j<MENU_SIZE;j++){
        int i=menu_order[j],x=66+j%2*108,y=69+25*(j/2)+(j>=6?6:0);
        if(i==g->cursor)pill(x-53,y-4,106,23,5,SUN);
        mid(x,y,actions[i],i==g->cursor?DEEP:j<6?C(98dfcb):j<12?MILK:MUTED);
    }
    h(28,138,184,C(37615b));
    h(28,247,184,C(37615b));
    if(g->notice==INVALID)mid(120,260,invalid_spot,CORAL);
    else if(g->notice==NO_NEW)mid(120,260,no_realm,SUN);
    else mid(120,260,help[g->cursor],MUTED);
}

static void guide(void){
    panel(12,38,216,244);
    mid(120,54,"Controls",SUN);
    mid(86,84,"Tap",MUTED);mid(170,84,"Hold",MUTED);
    const char *const short_press[]={"View","Speed","Menu"};
    const char *const long_press[]={"Pause/Play","UI on/off","Save game"};
    for(int i=0;i<3;i++){
        int y=111+i*31;
        keycap(i==2?24:29,y,i);mid(86,y,short_press[i],MILK);mid(170,y,long_press[i],MILK);
    }
    h(26,202,188,C(37615b));
    mid(120,215,"Hold for half a second",SUN);
    mid(120,239,"Hold OK to go back",MUTED);
}

static void book(const TideGame *g) {
    panel(7,26,226,268);
    mid(120,34,"History",SUN);
    const TideWorld *w=&g->world;
    for(int i=0;i<LOG_SIZE && (unsigned)i<w->reports;i++){
        const Report *r=&w->log[i];
        int y=55+i*19;
        if(g->row==i)pill(12,y-1,216,18,4,C(2c5357));
        int x=date_at(15,y,r->year,MUTED);
        event_text(r,x+5,y);
    }
}

#include "tide_pages.inc"

const uint16_t *tide_render(const TideGame *g,const TideWorld *w) {
    tick=(int)(g->ms/80u);
    bool full=g->quiet && g->page==MAP && !g->paused && g->notice==NONE && !g->save_error;
    int margin=full?TOP:0;
    base(w,margin);
    int mode=g->view>=CLOSE_UP?GEO:g->view;
    unsigned part=g->page==PAST && !g->row?0:g->part;
    land(w,mode);
    weather_ground(w,mode,part);
    if(mode!=WILD)cities(w,mode,part,g);
    if(mode==GEO)activity(w,(int)(part/80u));
    weather_draw(w,mode,part,margin);
    if(mode==GEO)cast_draw(g,w,(int)part,margin);
    if(g->view==CLOSE_UP && g->page!=TARGET && g->page!=PAST)magnify(g->left,g->top,2,margin);
    if(g->event_ms && !g->quiet && g->page==MAP && g->view<CLOSE_UP)marker(&g->focus,g->view);
    if(g->page==TARGET)target(g);
    if(!full)hud(g,w);
    if(g->page==CAST)cast_page(g);
    if(g->page==BIO)biography(g);
    if(g->page==CHRONICLE)chronicle(g);
    if(g->page==PAPER)paper(g);
    if(g->page==COURTS)court_page(g);
    if(g->page==MENU)menu(g);
    if(g->page==BOOK)book(g);
    if(g->page==GUIDE)guide();
    if(g->page==RESET){
        panel(18,104,204,112);
        mid(120,119,"Make a new world?",SUN);
        mid(120,145,"This replaces your save",MILK);
        pill(g->row?126:36,177,78,25,5,SUN);
        mid(75,182,"Keep",g->row?MILK:DEEP);
        mid(165,182,"Replace",g->row?DEEP:MILK);
    }
    return frame;
}
