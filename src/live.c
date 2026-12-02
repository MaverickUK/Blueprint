/* Screen-space drawing into EGA-aligned groups of eight pixels. Each 32-bit word
 * holds the four plane bytes in sequencer order. The paper is already planar. */
#include <stdlib.h>
#include <string.h>
#include "live.h"
PlaneWord canvas[200][STRIDE];
RowDamage live_dirty[200], damage_from[STRIDE], damage_until[STRIDE+1];
/* The damage bit of one plane word: DAMAGE_RANGE(b, b + 1), looked up once. */
static RowDamage word_bit[STRIDE];
DamageRuns damage_runs[2048];

/* A row has at most 41 words and eleven mask bits. Compile the contiguous
 * runs once, so marking costs one OR and presenting skips holes directly. */
static void init_damage(void)
{
    unsigned i, mask, bit, start;
    if (damage_from[0]) return;
    for (i=0; i<STRIDE; i++)
        damage_from[i]=(RowDamage)((2047u << (i/4)) & 2047u);
    for (i=1; i<=STRIDE; i++)
        damage_until[i]=(RowDamage)((1u << ((i+3)/4))-1u);
    for (i=0; i<STRIDE; i++)
        word_bit[i]=(RowDamage)(1u << (i/4));
    for (mask=1; mask<2048; mask++) {
        DamageRuns *list=damage_runs+mask;
        for (bit=0; bit<11;) {
            if (!(mask & (1u<<bit))) {bit++; continue;}
            start=bit++;
            while (bit<11 && (mask & (1u<<bit))) bit++;
            list->runs[list->count].first=(unsigned char)(start*4);
            list->runs[list->count++].end=(unsigned char)MIN(41,bit*4);
        }
    }
}
const unsigned char plane_code[16]={3,0,5,7,9,11,13,14,15,2,10,4,8,6,12,1};
const unsigned char plane_colour[16]={1,15,9,0,11,2,13,3,12,4,10,5,14,6,7,8};
static PlaneWord *paper,bits[256];
PlaneWord live_colors[16];
#define ink live_colors
static int shift,camx_last=-1,camy_last=-1,cols;
static unsigned char hud_ready[8];
/* The HUD's bar on the canvas (live_hud): whether its nine lines hold it, whole, and the
 * panning it was drawn with. */
static int hud_there,hud_there_shift;
int live_hud_lines,live_hud_serial;
static PlaneWord hud_rows[8][9][41];
extern unsigned live_glyph(char ch);
extern const unsigned char *live_sheet(void);
static PlaneWord pack8(const unsigned char *src)
{
    PlaneWord word=0;
    int i;
    for(i=0;i<8;i++)word|=ink[src[i]] & bits[128>>i];
    return word;
}
static int live_init(void)
{
    const unsigned char *src=live_sheet();
    int i;
    if(!src)return 0;
    for(i=0;i<256;i++)bits[i]=i*0x01010101U;
    for(i=0;i<16;i++){
        int p=plane_code[i];
        ink[i]=(p&1?255U:0)|(p&2?0xff00U:0)|(p&4?0xff0000U:0)|(p&8?0xff000000U:0);
    }
    paper=malloc(world_w*world_h*8*sizeof *paper);
    if(!paper)return 0;
    for(i=0;i<world_w*world_h*8;i++) paper[i]=pack8(src+8*i);
    init_damage();
    memset(live_dirty,0,sizeof live_dirty);
    return 1;
}
static void mark(int y,int lo,int hi)
{
    live_dirty[y] |= DAMAGE_RANGE(lo,hi);
}
void live_tile_update(int tx,int ty,const unsigned char *data)
{
    int i,y=ty*8-camy_last,col=tx-(camx_last>>3);
    PlaneWord *dst=paper+ty*8*world_w+tx;
    for(i=0;i<8;i++,dst+=world_w){
        *dst=pack8(data+i*8);
        if((unsigned)(y+i)<200 && (unsigned)col<(unsigned)cols)mark(y+i,col,col+1);
    }
    live_damage_tile(tx,ty);
}
#if defined(__WATCOMC__) && defined(__386__)
/* planes.asm: the damaged runs of every line copied back from the paper. */
extern void restore_rows(const PlaneWord *paper_at_screen,unsigned line_bytes,int words_shown);
#pragma aux restore_rows "*" parm [esi] [edx] [ecx] modify [eax ecx edx esi edi];
#else
static void restore_rows(const PlaneWord *src,unsigned line_bytes,int words_shown)
{
    int y,i,lo,hi;
    for(y=0;y<200;y++,src=(const PlaneWord *)((const char *)src+line_bytes)){
        const DamageRuns *list=&damage_runs[live_dirty[y]];
        for(i=0;i<list->count;i++){
            lo=list->runs[i].first;hi=MIN(words_shown,list->runs[i].end);
            if(lo<hi)memcpy(canvas[y]+lo,src+lo,(hi-lo)*4);
        }
    }
}
#endif

void live_begin(void)
{
    const PlaneWord *src=paper+gfx_camy*world_w+(gfx_camx>>3);
    int y,previous_cols=cols,moved=camx_last<0 || (gfx_camx>>3)!=(camx_last>>3) || gfx_camy!=camy_last;
    shift=gfx_camx&7;cols=40+(shift!=0);
    if(moved){
        for(y=0;y<200;y++,src+=world_w)memcpy(canvas[y],src,cols*4);
        hud_there=0;
    }else{
        /* The HUD's bar was the last thing drawn on its lines, and covers them. If it will
         * be drawn with the same panning, it can stay: nothing of those lines is put back
         * (live_hud draws it again only if something draws there first). With another
         * panning it's a different picture: then all of them are. */
        if(hud_there && hud_there_shift==shift){
            for(y=0;y<9;y++)live_dirty[y]=0;
        }else if(hud_there){
            for(y=0;y<9;y++)live_dirty[y]=DAMAGE_RANGE(0,cols);
            hud_there=0;
        }
        /* Only what was drawn on is put back: the damage says where, a run at a time. */
        restore_rows(src,(unsigned)world_w*sizeof *src,cols);
        if(previous_cols<cols)                  /* panned off a byte: its 41st word shows */
            for(y=0;y<200;y++,src+=world_w)canvas[y][40]=src[40];
    }
    memset(live_dirty,0,sizeof live_dirty);
    camx_last=gfx_camx;camy_last=gfx_camy;
}
#define MERGE(dst,mask,value) ((dst)=((dst)&~(mask))|((value)&(mask)))
static void dot(int x,int y,PlaneWord color)
{
    int b;PlaneWord mask;
    if((unsigned)x>=320 || (unsigned)y>=200)return;
    x+=shift;b=x>>3;mask=bits[128>>(x&7)];
    MERGE(canvas[y][b],mask,color);
    live_dirty[y]|=word_bit[b];
}
void live_pixel(int x,int y,int c){dot(x,y,ink[c]);}
static void span(int y,int x,int end,PlaneWord color,unsigned pattern,int restore)
{
    int left,right,b;
    PlaneWord m,fill=bits[pattern],*d;
    const PlaneWord *bg;
    if((unsigned)y>=200 || end<=0 || x>=320)return;
    x=MAX(0,x)+shift;end=MIN(320,end)+shift;if(x>=end)return;
    left=x>>3;right=(end-1)>>3;mark(y,left,right+1);
    d=canvas[y];bg=paper+(gfx_camy+y)*world_w+(gfx_camx>>3);
    m=bits[255>>(x&7)]&fill;
    if(left==right){
        m&=bits[(255<<(7-((end-1)&7)))&255];
        MERGE(d[left],m,restore?bg[left]:color);return;
    }
    MERGE(d[left],m,restore?bg[left]:color);
    if(restore)for(b=left+1;b<right;b++) d[b]=bg[b];
    else if(pattern==255)for(b=left+1;b<right;b++) d[b]=color;
    else for(b=left+1;b<right;b++)MERGE(d[b],fill,color);
    m=bits[(255<<(7-((end-1)&7)))&255]&fill;
    MERGE(d[right],m,restore?bg[right]:color);
}
void live_rect(int x,int y,int w,int h,int c)
{
    int e=MIN(y+h,200),from=(x+shift)>>3,end=(x+w-1+shift)>>3;
    PlaneWord m,rm;
    if(w>0 && w<=8 && x>=0 && x+w<=320 && y>=0 && y+h<=200){
        /* On the screen and no wider than a plane word: one word a line, or two side by
         * side. The masks, the ink under them and the damage are the same on every line. */
        PlaneWord colour=ink[c],second,*d=&canvas[y][from];
        RowDamage damage=word_bit[from],*dirty=live_dirty+y;
        m=bits[255>>((x+shift)&7)];rm=bits[(255<<(7-((x+w-1+shift)&7)))&255];
        if(end==from){
            m&=rm;colour&=m;m=~m;
            for(;y<e;y++,d+=STRIDE,dirty++){*d=(*d&m)|colour;*dirty|=damage;}
        }else{
            second=colour&rm;colour&=m;m=~m;rm=~rm;damage|=word_bit[end];
            for(;y<e;y++,d+=STRIDE,dirty++){
                d[0]=(d[0]&m)|colour;d[1]=(d[1]&rm)|second;*dirty|=damage;
            }
        }
        return;
    }
    for(y=MAX(y,0);y<e;y++)span(y,x,x+w,ink[c],255,0);
}
/* Hardware pan cancels the camera's pixel offset. A tile-wide horizontal
 * dimension therefore starts on a plane byte, and a vertical one and both
 * arrowheads fit in a single byte. Keep the clipped cases with the caller. */
int live_dimension(int a,int b,int at,int horizontal,int c)
{
    int first,last,y,col,sub;
    PlaneWord colour=ink[c],m,n,*d;
    RowDamage damage;
    if (horizontal) {
        static const unsigned char left[6]={128,144,160,255,160,144};
        static const unsigned char right[6]={1,9,5,255,5,9};
        if(a<0 || b>=320 || at<3 || at>197 || ((a+shift)&7) || ((b+shift)&7)!=7) return 0;
        first=(a+shift)>>3;last=(b+shift)>>3;
        damage=DAMAGE_RANGE(first,first+1)|DAMAGE_RANGE(last,last+1);
        for(y=0;y<6;y++){
            d=canvas[at-3+y];
            if(y==3){
                for(col=first;col<=last;col++)d[col]=colour;
                live_dirty[at]|=DAMAGE_RANGE(first,last+1);
            }else{
                m=bits[left[y]];n=bits[right[y]];
                MERGE(d[first],m,colour);MERGE(d[last],n,colour);
                live_dirty[at-3+y]|=damage;
            }
        }
    } else {
        if(a<0 || b>=200 || at<3 || at>317) return 0;
        sub=(at+shift)&7;
        if(sub!=3 && sub!=4)return 0;
        col=(at+shift)>>3;damage=DAMAGE_RANGE(col,col+1);
        m=bits[128>>sub];n=m&colour;
        for(y=a;y<=b;y++){
            canvas[y][col]=(canvas[y][col]&~m)|n;
            live_dirty[y]|=damage;
        }
        m=bits[252>>(sub-3)];
        MERGE(canvas[a][col],m,colour);MERGE(canvas[b][col],m,colour);
        m=bits[(128>>(sub-1))|(128>>(sub+1))];
        MERGE(canvas[a+2][col],m,colour);MERGE(canvas[b-2][col],m,colour);
        m=bits[(128>>(sub-2))|(128>>(sub+2))];
        MERGE(canvas[a+3][col],m,colour);MERGE(canvas[b-3][col],m,colour);
    }
    return 1;
}
void live_clear(int c){live_rect(0,0,320,200,c);}
void live_dither_rect(int x,int y,int w,int h,int c,int phase)
{
    int e=MIN(y+h,200);
    if(w==8 && x>=0 && x<=312 && !((x+shift)&7)){
        /* A whole tile on the screen is one plane word a line: no edges to mask. */
        PlaneWord *d,colour=ink[c],fill;
        RowDamage *dirty,damage=word_bit[(x+shift)>>3];
        y=MAX(y,0);
        d=&canvas[y][(x+shift)>>3];dirty=live_dirty+y;
        for(;y<e;y++,d+=STRIDE,dirty++){
            fill=((y+phase+shift)&1)?0x55555555U:0xaaaaaaaaU;
            *d=(*d&~fill)|(colour&fill);
            *dirty|=damage;
        }
        return;
    }
    for(y=MAX(y,0);y<e;y++)span(y,x,x+w,ink[c],((y+phase+shift)&1)?0x55:0xaa,0);
}
void live_restore(int x,int y,int w,int h)
{
    int end=y+h;for(;y<end;y++)span(y,x,x+w,0,255,1);
}
static void column(int x,int y,int h,PlaneWord colour);
static void stroke(int x,int y,int x1,int y1,int c,int thick,int on,int off)
{
    int dx=ABS(x1-x),dy=-ABS(y1-y),sx=x<x1?1:-1,sy=y<y1?1:-1;
    int err=dx+dy,e,phase=0;
    if(thick==1 && (unsigned)x<320 && (unsigned)x1<320 && (unsigned)y<200 && (unsigned)y1<200){
        /* A thin line with both ends on the screen is all on it: no pixel needs clipping,
         * and stepping along it is stepping through the plane words. The same steps, and
         * the same dashes, as below. */
        static const PlaneWord pixel[8]={0x80808080U,0x40404040U,0x20202020U,0x10101010U,
                                         0x08080808U,0x04040404U,0x02020202U,0x01010101U};
        PlaneWord colour=ink[c],m,*line=canvas[y],*d;
        RowDamage *dirty=live_dirty+y;
        int col=x+shift,step=sy*STRIDE;
        for(;;){
            if(!off || phase<on){
                d=line+(col>>3);m=pixel[col&7];
                *d=(*d&~m)|(colour&m);
                *dirty|=word_bit[col>>3];
            }
            if(x==x1 && y==y1)return;
            if(++phase==on+off)phase=0;
            e=2*err;
            if(e>=dy){err+=dy;x+=sx;col+=sx;}
            if(e<=dx){err+=dx;y+=sy;line+=step;dirty+=sy;}
        }
    }
    for(;;){
        if(!off || phase<on){
            if(thick==1)dot(x,y,ink[c]);
            else live_rect(x-thick/2,y-thick/2,thick,thick,c);
        }
        if(x==x1 && y==y1)break;
        if(++phase==on+off)phase=0;
        e=2*err;
        if(e>=dy){err+=dy;x+=sx;}
        if(e<=dx){err+=dx;y+=sy;}
    }
}
void live_line(int x,int y,int x1,int y1,int c)
{
    if(y==y1)span(y,MIN(x,x1),MAX(x,x1)+1,ink[c],255,0);
    else if(x==x1)column(x,MIN(y,y1),ABS(y1-y)+1,ink[c]);
    else stroke(x,y,x1,y1,c,1,1,0);
}
void live_thick_line(int x,int y,int x1,int y1,int t,int c){stroke(x,y,x1,y1,c,t,1,0);}
void live_dashed_line(int x,int y,int x1,int y1,int c,int on,int off){stroke(x,y,x1,y1,c,1,on,off);}
void live_box(int x,int y,int w,int h,int c)
{
    live_rect(x,y,w,1,c);live_rect(x,y+h-1,w,1,c);live_rect(x,y+1,1,h-2,c);live_rect(x+w-1,y+1,1,h-2,c);
}
/* Templates are populated lazily from each tile that arrives. The recording supplies
 * normal 8x8 source pixels, never a pointer into a presorted sprite library. */
typedef struct { int valid;unsigned char src[64];PlaneWord rows[8]; } TileCache;
static TileCache cached_tiles[32];
static TileCache *last_tile;
void live_tile(int x,int y,const unsigned char *s)
{
    int i,j,b,at,slot;
    PlaneWord left,right,hi,lo,v;
    TileCache *tile=last_tile;
    if(x<0 || x+8>320 || y<0 || y+8>200){
        for(i=0;i<8;i++)for(j=0;j<8;j++)dot(x+j,y+i,ink[*s++]);
        return;
    }
    if(!tile || memcmp(s,tile->src,64)){
        slot=(s[0]*13+s[1]*11+s[11]*7+s[29]+s[61])&31;
        for(j=0;j<32;j++,slot=(slot+1)&31){
            tile=cached_tiles+slot;
            if(!tile->valid || !memcmp(tile->src,s,64))break;
        }
        if(j==32 || !tile->valid){
            tile->valid=1;memcpy(tile->src,s,64);
            for(i=0;i<8;i++) tile->rows[i]=pack8(s+i*8);
        }
        last_tile=tile;
    }
    b=(x+shift)>>3;at=(x+shift)&7;
    left=bits[255>>at];right=~left;
    for(i=0;i<8;i++){
        v=tile->rows[i];
        if(!at)canvas[y+i][b]=v;
        else{
            hi=(v>>at)&left;lo=(v<<(8-at))&right;
            canvas[y+i][b]=(canvas[y+i][b]&right)|hi;
            canvas[y+i][b+1]=(canvas[y+i][b+1]&left)|lo;
        }
        mark(y+i,b,b+1+(at!=0));
    }
}
static void live_hud_fast(int save)
{
    static PlaneWord saved[9][41];
    static int captured;
    int y,b,delta,dist;
    PlaneWord m,other,w;
    if(save){
        for(y=0;y<9;y++)memcpy(saved[y],canvas[y],cols*4);
        captured=shift;memset(hud_ready,0,8);
        hud_there=1;hud_there_shift=shift;live_hud_lines=9;live_hud_serial++;
        return;                                 /* a new bar */
    }
    if(!hud_ready[shift]){
        delta=shift-captured;dist=ABS(delta);
        if(!dist){for(y=0;y<9;y++)memcpy(hud_rows[shift][y],saved[y],cols*4);}
        else{
            m=bits[255>>dist];other=~m;
            for(y=0;y<9;y++)for(b=0;b<cols;b++){
                if(delta>0)w=((saved[y][b]>>dist)&m)|(b?((saved[y][b-1]<<(8-dist))&other):0);
                else w=((saved[y][b]<<dist)&bits[(255<<dist)&255])|(b<40?((saved[y][b+1]>>(8-dist))&bits[255>>(8-dist)]):0);
                hud_rows[shift][y][b]=w;
            }
        }
        hud_ready[shift]=1;
    }
    {
        /* Is the bar still there from the last frame (live_begin left it), and has anything
         * drawn on its lines in this one? There and untouched, the canvas is right already.
         * Its lines aren't marked as damage here: whether a page needs them compared is the
         * page's business (plat_dos.c's live_present, from live_hud_lines and _serial). */
        int still=hud_there && hud_there_shift==shift;
        RowDamage touched=0;
        for(y=0;y<9;y++)touched|=live_dirty[y];
        if(!still || touched)for(y=0;y<9;y++){
            if(!shift)memcpy(canvas[y],hud_rows[0][y],40*4);
            else{
                m=bits[255>>shift];MERGE(canvas[y][0],m,hud_rows[shift][y][0]);
                memcpy(canvas[y]+1,hud_rows[shift][y]+1,39*4);
                m=~m;MERGE(canvas[y][40],m,hud_rows[shift][y][40]);
            }
        }
        hud_there=1;hud_there_shift=shift;live_hud_lines=9;
    }
}


void live_text(int x,int y,const char *s,int c)
{
    int row,v;unsigned g;
    int b,at;PlaneWord m,*dst;
    for(;*s;s++,x+=4){
        g=live_glyph(*s);if(!g)continue;
        if(x<0 || x+3>320 || y<0 || y+5>200){
            for(row=0;row<5;row++,g>>=3){
                if(g&1)dot(x,y+row,ink[c]);if(g&2)dot(x+1,y+row,ink[c]);if(g&4)dot(x+2,y+row,ink[c]);
            }
            continue;
        }
        at=(x+shift)&7;b=(x+shift)>>3;
        for(row=0;row<5;row++,g>>=3){
            static const unsigned short rev[8]={0,0x8000,0x4000,0xc000,0x2000,0xa000,0x6000,0xe000};
            v=rev[g&7]>>at;if(!v)continue;
            dst=canvas[y+row]+b;m=bits[v>>8];MERGE(dst[0],m,ink[c]);
            if(v&255){m=bits[v&255];MERGE(dst[1],m,ink[c]);}
            mark(y+row,b,b+1+((v&255)!=0));
        }
    }
}
typedef struct {
    char text[64];
    int w,c,at,valid;
    PlaneWord stamp[7][34];
} Label;
static Label labels[32];
void live_paper_label(int x,int y,const char *s,int w,int c)
{
    int at=(x-1+shift)&7,b=(x-1+shift)>>3,n=(at+w+8)>>3;
    int len=(int)strlen(s),hi=(at+w)&7,row,j,pos,col,k,slot;
    PlaneWord lmask=bits[255>>at],rmask=bits[(255<<(7-hi))&255],mask,*dst;
    unsigned g;
    Label *label;
    if(x<1 || y<1 || x+w>320 || y+5>=200 || n>34 || len>=64){
        live_rect(x-1,y-1,w+1,7,C_BLUE);live_text(x,y,s,c);return;
    }
    slot=(w*7+c*13+at+((unsigned char)s[0])*3+(len?s[len-1]:0))&31;
    label=labels+slot;
    if(!label->valid || label->at!=at || label->c!=c || label->w!=w || strcmp(label->text,s)){
        label->valid=1;label->c=c;label->w=w;label->at=at;strcpy(label->text,s);
        for(row=0;row<7;row++)for(j=0;j<n;j++)label->stamp[row][j]=ink[C_BLUE];
        for(j=0;s[j];j++){
            g=live_glyph(s[j]);
            for(row=1;row<=5;row++)for(col=0;col<3;col++,g>>=1)if(g&1){
                pos=at+1+4*j+col;mask=bits[128>>(pos&7)];
                MERGE(label->stamp[row][pos>>3],mask,ink[c]);
            }
        }
    }
    {
        const RowDamage damage=DAMAGE_RANGE(b,b+n);
        const PlaneWord *from;
        for(row=0;row<7;row++){
            k=y-1+row;dst=canvas[k]+b;from=label->stamp[row];
            if(n==1){mask=lmask&rmask;MERGE(dst[0],mask,from[0]);}
            else{
                MERGE(dst[0],lmask,from[0]);
                for(j=1;j<n-1;j++)dst[j]=from[j];   /* a few words: a call to copy them costs more */
                MERGE(dst[n-1],rmask,from[n-1]);
            }
            live_dirty[k]|=damage;
        }
    }
}


void live_text_big(int x,int y,const char *s,int c)
{
    unsigned g;int row,col;
    for(;*s;s++,x+=8){g=live_glyph(*s);for(row=0;row<5;row++)for(col=0;col<3;col++,g>>=1)if(g&1)live_rect(x+2*col,y+2*row,2,2,c);}
}
void live_hud(int save){live_hud_fast(save);}

void live_circle(int cx, int cy, int r, int c)
{
    int x = r, y = 0, err = 1 - r;

    while (x >= y) {
        live_pixel(cx + x, cy + y, c); live_pixel(cx - x, cy + y, c);
        live_pixel(cx + x, cy - y, c); live_pixel(cx - x, cy - y, c);
        live_pixel(cx + y, cy + x, c); live_pixel(cx - y, cy + x, c);
        live_pixel(cx + y, cy - x, c); live_pixel(cx - y, cy - x, c);
        y++;
        if (err < 0) {
            err += 2 * y + 1;
        } else {
            x--;
            err += 2 * (y - x) + 1;
        }
    }
}

void live_disc(int cx, int cy, int r, int c)
{
    int y, w;

    for (y = -r; y <= r; y++) {
        w = isqrt(r * r - y * y);
        live_rect(cx - w, cy + y, 2 * w + 1, 1, c);
    }
}

int live_text_advance(int x, int y, const char *s, int c){live_text(x,y,s,c);return (int)strlen(s)*4;}
int live_text_big_advance(int x, int y, const char *s, int c){live_text_big(x,y,s,c);return (int)strlen(s)*8;}
int direct_mode,direct_drawing;

void live_ink_tile(int x,int y,const unsigned char *rows)
{
    int row,b=(x+shift)>>3,clip=255;
    PlaneWord m;
    if(x<=-8 || x>=320 || y<=-8 || y>=200)return;
    if(x<0)clip>>=-x;
    if(x>312)clip&=(255<<(x-312))&255;
    for(row=MAX(0,-y);row<MIN(8,200-y);row++){
        m=bits[clip&rows[row]];
        if(m){MERGE(canvas[y+row][b],m,ink[C_LGREEN]);mark(y+row,b,b+1);}
    }
}

/* One pixel column, h lines from (x, y): what live_rect(x, y, 1, h, c) draws, clipped the
 * same way, with the mask, the ink and the damage bit worked out once for the column. */
static void column(int x,int y,int h,PlaneWord colour)
{
    /* (h below 1 draws nothing, as there.) */
    int e=y+h,b;
    PlaneWord m,*d;
    RowDamage damage,*dirty;
    if((unsigned)x>=320)return;
    if(y<0)y=0;
    if(e>200)e=200;
    if(y>=e)return;
    x+=shift;b=x>>3;m=bits[128>>(x&7)];colour&=m;m=~m;
    d=&canvas[y][b];dirty=live_dirty+y;damage=word_bit[b];
    for(;y<e;y++,d+=STRIDE,dirty++){*d=(*d&m)|colour;*dirty|=damage;}
}

/* draw_flames (world.c) for the planar frame: six embers, then three tongues of flame,
 * each a red column with its lower half yellow. The random numbers are taken in the order
 * the compiled gfx calls take them (an ember's colour, then its line, then its column), so
 * a frame is the same pixel for pixel; they come from the inline generator (common.h), and
 * the pixels go straight into the plane words. A burning bridge is a dozen of these a
 * frame, and through the general calls each cost a 486DLC a third of a millisecond. */
void live_flames(int sx,int sy)
{
    int k,x,y,h,b;
    unsigned r;
    PlaneWord m,colour,*d;
    for(k=0;k<6;k++){
        r=VRND_WORD();colour=ink[(r&1)?C_YELLOW:C_LRED];
        r=VRND_WORD();y=sy+(int)(r&7);
        r=VRND_WORD();x=sx+(int)(r&7);
        if((unsigned)x>=320 || (unsigned)y>=200)continue;
        x+=shift;b=x>>3;m=bits[128>>(x&7)];
        d=&canvas[y][b];*d=(*d&~m)|(colour&m);
        live_dirty[y]|=word_bit[b];
    }
    for(k=0;k<3;k++){
        r=VRND_WORD();x=sx+(int)(r&7);
        r=VRND_WORD();h=2+(int)MOD6_16(r);
        column(x,sy-h,h,ink[C_LRED]);
        column(x,sy-h/2,h/2,ink[C_YELLOW]);
    }
}

void live_pack_tile(const unsigned char *pixels,PlaneWord *rows)
{
    int i;
    for(i=0;i<8;i++)rows[i]=pack8(pixels+i*8);
}

/* live_tile's copy, for a tile whose plane words are kept by the caller (a creaking tile
 * is the same picture every frame, moved a pixel): no search for it, no compare. */
void live_tile_rows(int x,int y,const PlaneWord *rows)
{
    int i,b=(x+shift)>>3,at=(x+shift)&7;
    PlaneWord left,right,v,*d=&canvas[y][b];
    RowDamage damage,*dirty=live_dirty+y;
    if(!at){
        damage=word_bit[b];
        for(i=0;i<8;i++,d+=STRIDE){*d=rows[i];dirty[i]|=damage;}
        return;
    }
    left=bits[255>>at];right=~left;damage=(RowDamage)(word_bit[b]|word_bit[b+1]);
    for(i=0;i<8;i++,d+=STRIDE){
        v=rows[i];
        d[0]=(d[0]&right)|((v>>at)&left);
        d[1]=(d[1]&left)|((v<<(8-at))&right);
        dirty[i]|=damage;
    }
}

int direct_requested, live_ready;
static int allocation_failed;

void live_forget(void)
{
    free(paper);
    paper=0;
    camx_last=camy_last=-1;
    allocation_failed=0;
    direct_mode=live_ready=0;
    memset(hud_ready,0,sizeof hud_ready);
    hud_there=live_hud_lines=0;
    live_invalidate_pages();
}

int live_prepare(void)
{
    if(!direct_requested || !live_available() || allocation_failed)return 0;
    if(!paper && !live_init()){allocation_failed=1;return 0;}
    return 1;
}

/* Save recordings or validate the actual video page without putting reads
 * from slow video memory into ordinary interactive frames. */
void live_unpack(unsigned char *dst)
{
    int y,x,bit;
    PlaneWord v;
    for(y=0;y<200;y++)for(x=0;x<320;x++){
        bit=7-((x+shift)&7);v=canvas[y][(x+shift)>>3]>>bit;
        *dst++=plane_colour[(v&1)|((v>>7)&2)|((v>>14)&4)|((v>>21)&8)];
    }
}
