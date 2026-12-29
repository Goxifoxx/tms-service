// TMS Service's - Native Windows panel (Win32 + GDI+)
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#define WINVER 0x0601
#define _WIN32_WINNT 0x0601
#define _WIN32_IE 0x0600
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <commctrl.h>
#include <gdiplus.h>
#include <string>
#include <vector>
#include <algorithm>
using namespace Gdiplus;
static inline int imin(int a,int b){return a<b?a:b;}

#pragma comment(lib,"gdiplus.lib")
#pragma comment(lib,"msimg32.lib")

// ---------- palette ----------
#define C_BG      RGB(12,12,14)
#define C_PANEL   RGB(20,20,24)
#define C_PANEL2  RGB(26,26,31)
#define C_LINE    RGB(38,38,44)
#define C_TXT     RGB(233,233,236)
#define C_MUT     RGB(139,139,147)
#define C_RED     RGB(255,47,62)
#define C_RED2    RGB(194,23,37)
#define C_GREEN   RGB(54,199,111)
#define C_AMBER   RGB(224,165,0)
#define C_BLUE    RGB(58,123,213)
#define C_SIDE    RGB(10,10,12)

static const int SIDEW = 248;
static const int TOPH  = 64;

// ---------- globals ----------
HINSTANCE g_hInst;
HWND g_hwnd, g_edEmail, g_edPass, g_edSearch;
Image* g_logo = nullptr;
ULONG_PTR g_gdiToken;
int  g_screen = 0;        // 0=login 1=dashboard
int  g_nav = 0;           // active nav index
int  g_hoverLogin = 0;    // hover login btn
int  g_fade = 100;        // login fade-in 0..100
int  g_loading = 0;       // login button loading state
int  g_spin = 0;          // spinner frame
int  g_focus = 0;         // 0 none, 1 email, 2 password (red border)
int  g_caret = 1;         // caret blink
wchar_t g_email[128]={0}; int g_emLen=0;   // custom text buffers (layered window)
wchar_t g_pass[128]={0};  int g_pwLen=0;
#define T_FADE  1
#define T_LOAD  2
#define T_CARET 3
#define MARGIN  12        // small transparent margin for anti-aliased rounded corners
HFONT fTitle,fH,fBody,fBold,fSmall,fKpi,fBrand,fNav;
Gdiplus::Font *gfBody=0,*gfBold=0,*gfSmall=0,*gfBtn=0; // GDI+ fonts for layered text

// clickable rects
RECT rLoginBtn, rLogout, rNav[6];
int  g_navCount = 6;
const wchar_t* NAVES[6] = {L"Tableau de bord",L"Clients",L"Services",L"Commandes",L"Factures",L"Paramètres"};
RECT rLang, rForgot, rClose, rMin, rEmail, rPass; int g_lang=0;
const wchar_t* LANGS[4]={L"Français",L"English",L"Español",L"Deutsch"};

// ---------- helpers ----------
HFONT mkFont(int sz,int w){return CreateFontW(-sz,0,0,0,w,0,0,0,DEFAULT_CHARSET,OUT_TT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,VARIABLE_PITCH,L"Segoe UI");}

void fillRound(HDC dc,int x,int y,int w,int h,int r,COLORREF c){
    HBRUSH b=CreateSolidBrush(c);HPEN p=CreatePen(PS_SOLID,1,c);
    HGDIOBJ ob=SelectObject(dc,b),op=SelectObject(dc,p);
    RoundRect(dc,x,y,x+w,y+h,r,r);
    SelectObject(dc,ob);SelectObject(dc,op);DeleteObject(b);DeleteObject(p);
}
void strokeRound(HDC dc,int x,int y,int w,int h,int r,COLORREF line){
    HBRUSH b=(HBRUSH)GetStockObject(NULL_BRUSH);HPEN p=CreatePen(PS_SOLID,1,line);
    HGDIOBJ ob=SelectObject(dc,b),op=SelectObject(dc,p);
    RoundRect(dc,x,y,x+w,y+h,r,r);
    SelectObject(dc,ob);SelectObject(dc,op);DeleteObject(p);
}
void txt(HDC dc,const wchar_t*s,int x,int y,int w,int h,COLORREF c,HFONT f,UINT fl){
    SetTextColor(dc,c);HGDIOBJ of=SelectObject(dc,f);RECT r={x,y,x+w,y+h};
    DrawTextW(dc,s,-1,&r,fl|DT_SINGLELINE|DT_NOPREFIX);SelectObject(dc,of);
}

void loadLogo(){
    HRSRC h=FindResourceW(g_hInst,L"LOGO",RT_RCDATA);
    if(!h)return; HGLOBAL g=LoadResource(g_hInst,h); if(!g)return;
    DWORD sz=SizeofResource(g_hInst,h); void*p=LockResource(g);
    HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE,sz); if(!mem)return;
    void*mp=GlobalLock(mem); memcpy(mp,p,sz); GlobalUnlock(mem);
    IStream*st=nullptr; if(CreateStreamOnHGlobal(mem,TRUE,&st)==S_OK){ g_logo=Image::FromStream(st); st->Release(); }
}
void drawLogo(HDC dc,int x,int y,int d){
    if(g_logo && g_logo->GetLastStatus()==Ok){
        Graphics gr(dc); gr.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        gr.SetSmoothingMode(SmoothingModeAntiAlias);
        gr.DrawImage(g_logo,x,y,d,d); return;
    }
    fillRound(dc,x,y,d,d,d,C_RED2); // fallback badge
}

// ---------- login geometry ----------
#define LG_W 510
#define LG_H 415
#define FLD_H 38
#define BTN_H 37
static void loginGeo(int&cx,int&W,int&y0,int&H){
    // card is inset by MARGIN inside the (transparent) window; margin = soft shadow room
    cx=MARGIN; W=LG_W; y0=MARGIN; H=LG_H;
}
static void roundPath(GraphicsPath&p,int x,int y,int w,int h,int r){
    p.AddArc(x,y,r,r,180,90);p.AddArc(x+w-r,y,r,r,270,90);
    p.AddArc(x+w-r,y+h-r,r,r,0,90);p.AddArc(x,y+h-r,r,r,90,90);p.CloseFigure();
}
static void fieldMetrics(int cx,int W,int&fx,int&fw){ fw=imin(368,W-80); fx=cx+(W-fw)/2; }
static int fieldTop(int y0,int i){return y0+124+i*50;}

// GDI+ text (sets alpha, required for a layered window; GDI text would be invisible)
static void gtext(Graphics&gg,const wchar_t*s,Gdiplus::Font*f,Color c,int x,int y,int w,int h,int align){
    SolidBrush b(c);StringFormat sf;
    sf.SetAlignment(align==1?StringAlignmentCenter:align==2?StringAlignmentFar:StringAlignmentNear);
    sf.SetLineAlignment(StringAlignmentCenter);sf.SetFormatFlags(StringFormatFlagsNoWrap);
    RectF r((REAL)x,(REAL)y,(REAL)w,(REAL)h);gg.DrawString(s,-1,f,r,&sf,&b);
}
static REAL gwidth(Graphics&gg,const wchar_t*s,Gdiplus::Font*f){
    RectF bb;gg.MeasureString(s,-1,f,PointF(0,0),&bb);return bb.Width;
}
static void iconUserG(Graphics&g,int x,int y){
    g.SetSmoothingMode(SmoothingModeAntiAlias);Pen p(Color(255,150,140,145),1.8f);
    g.DrawEllipse(&p,x+5,y+1,8,8);GraphicsPath gp;gp.AddArc(x+1,y+11,16,14,180,180);g.DrawPath(&p,&gp);
}
static void iconLockG(Graphics&g,int x,int y){
    g.SetSmoothingMode(SmoothingModeAntiAlias);Pen p(Color(255,150,140,145),1.8f);
    g.DrawArc(&p,x+4,y,10,12,180,180);SolidBrush b(Color(255,150,140,145));g.FillRectangle(&b,x+2,y+7,14,11);
}

// ---------- draw the whole login onto an opaque HDC (alpha supplied later by the mask) ----------
// Shapes via GDI+, text via GDI (DrawTextW) so it renders reliably; the geometric mask makes
// every pixel inside the card fully opaque, so GDI text (which writes no alpha) still shows.
void drawLoginContent(HDC dc){
    SetBkMode(dc,TRANSPARENT);
    int cx,W,y0,H; loginGeo(cx,W,y0,H);
    int fx,fw; fieldMetrics(cx,W,fx,fw); int fh=FLD_H;
    int by=fieldTop(y0,1)+fh+18, bh=BTN_H;
    int lw=116,lh=32,lx=cx+W-lw-18,ly=y0+H-lh-14;
    rMin  ={cx+W-58,y0+8,cx+W-36,y0+30};
    rClose={cx+W-32,y0+8,cx+W-10,y0+30};
    rLoginBtn={fx,by,fx+fw,by+bh};
    rLang={lx,ly,lx+lw,ly+lh};
    // ---- shapes (GDI+) ----
    { Graphics gg(dc); gg.SetSmoothingMode(SmoothingModeAntiAlias);
      GraphicsPath card; roundPath(card,cx,y0,W-1,H-1,15);
      LinearGradientBrush cg(Point(cx,y0),Point(cx,y0+H),Color(255,46,18,24),Color(255,14,10,11));
      gg.FillPath(&cg,&card);
      Pen bd(Color(46,255,255,255),1); gg.DrawPath(&bd,&card);
      // window controls
      Pen mp(Color(255,185,176,180),1.6f);mp.SetStartCap(LineCapRound);mp.SetEndCap(LineCapRound);
      int my=y0+20; gg.DrawLine(&mp,cx+W-54,my,cx+W-42,my);
      Pen xp(Color(255,222,120,126),1.6f);xp.SetStartCap(LineCapRound);xp.SetEndCap(LineCapRound);
      int xy=y0+13; gg.DrawLine(&xp,cx+W-28,xy,cx+W-16,xy+12);gg.DrawLine(&xp,cx+W-28,xy+12,cx+W-16,xy);
      if(g_logo&&g_logo->GetLastStatus()==Ok) gg.DrawImage(g_logo,cx+W/2-25,y0+24,50,50);
      // fields
      for(int i=0;i<2;i++){ int ft=fieldTop(y0,i);
        if(i==0) rEmail={fx,ft,fx+fw,ft+fh}; else rPass={fx,ft,fx+fw,ft+fh};
        GraphicsPath fp; roundPath(fp,fx,ft,fw,fh,9);
        SolidBrush fb(Color(255,20,14,16)); gg.FillPath(&fb,&fp);
        if(g_focus==i+1){ Pen fpn(Color(255,196,40,52),1.4f); gg.DrawPath(&fpn,&fp); }
        else { Pen fpn(Color(255,52,48,50),1); gg.DrawPath(&fpn,&fp); }
        if(i==0) iconUserG(gg,fx+fw-30,ft+(fh-20)/2);
        else     iconLockG(gg,fx+fw-30,ft+(fh-20)/2);
      }
      // button
      GraphicsPath bp; roundPath(bp,fx,by,fw,bh,8);
      LinearGradientBrush bg(Point(fx,by),Point(fx,by+bh),
        g_hoverLogin?Color(255,112,22,30):Color(255,90,18,24),
        g_hoverLogin?Color(255,72,14,18):Color(255,52,10,14));
      gg.FillPath(&bg,&bp);
      Pen bpn(Color(255,74,24,30),1); gg.DrawPath(&bpn,&bp);
      if(g_loading){ Pen sp(Color(255,235,235,235),3);sp.SetStartCap(LineCapRound);sp.SetEndCap(LineCapRound);
        gg.DrawArc(&sp,fx+fw/2-54,by+bh/2-8,16,16,(REAL)(g_spin*55),270); }
      // language pill
      GraphicsPath p2; roundPath(p2,lx,ly,lw,lh,8);
      SolidBrush pg(Color(255,28,28,31));gg.FillPath(&pg,&p2);
      Pen pn(Color(255,56,56,62),1);gg.DrawPath(&pn,&p2);
      SolidBrush tb(Color(255,150,150,156));
      PointF tri[3]={{(REAL)(lx+lw-22),(REAL)(ly+lh/2-2)},{(REAL)(lx+lw-12),(REAL)(ly+lh/2-2)},{(REAL)(lx+lw-17),(REAL)(ly+lh/2+3)}};
      gg.FillPolygon(&tb,tri,3);
    }
    // ---- text (GDI) ----
    txt(dc,L"Please enter your credentials to continue.",cx,y0+82,W,22,RGB(233,233,236),fBold,DT_CENTER|DT_VCENTER);
    const wchar_t* ph[2]={L"Email",L"Password"};
    for(int i=0;i<2;i++){ int ft=fieldTop(y0,i);
        wchar_t shown[160]; int len=(i==0)?g_emLen:g_pwLen;
        if(i==1){for(int k=0;k<len&&k<159;k++)shown[k]=L'\u2022';shown[imin(len,159)]=0;}
        else {wcsncpy(shown,g_email,159);shown[159]=0;}
        int tx=fx+15, tw=fw-15-40;
        if(len==0 && g_focus!=i+1) txt(dc,ph[i],tx,ft,tw,fh,RGB(120,114,118),fBody,DT_LEFT|DT_VCENTER);
        else txt(dc,shown,tx,ft,tw,fh,RGB(240,240,244),fBody,DT_LEFT|DT_VCENTER);
        if(g_focus==i+1 && g_caret){ SIZE s={0,0}; if(len){HGDIOBJ of=SelectObject(dc,fBody);GetTextExtentPoint32W(dc,shown,(int)wcslen(shown),&s);SelectObject(dc,of);}
            HBRUSH cb=CreateSolidBrush(RGB(235,235,235)); RECT cr={tx+s.cx+1,ft+10,tx+s.cx+2,ft+fh-10}; FillRect(dc,&cr,cb); DeleteObject(cb); }
    }
    if(g_loading){
        txt(dc,L"Connexion...",fx+18,by,fw,bh,RGB(240,240,240),fH,DT_CENTER|DT_VCENTER);
    } else {
        SIZE s;{HGDIOBJ of=SelectObject(dc,fH);GetTextExtentPoint32W(dc,L"Login",5,&s);SelectObject(dc,of);}
        int tot=s.cx+24, sx=fx+fw/2-tot/2;
        txt(dc,L"\u2192",sx,by,20,bh,RGB(255,47,62),fH,DT_LEFT|DT_VCENTER);
        txt(dc,L"Login",sx+26,by,s.cx+12,bh,RGB(245,245,245),fH,DT_LEFT|DT_VCENTER);
    }
    {const wchar_t*a=L"Forgot password?  ";const wchar_t*b=L"discord.gg/tmservice";
     SIZE sa,sb;HGDIOBJ of=SelectObject(dc,fSmall);
     GetTextExtentPoint32W(dc,a,(int)wcslen(a),&sa);GetTextExtentPoint32W(dc,b,(int)wcslen(b),&sb);SelectObject(dc,of);
     int tot=sa.cx+sb.cx, sx=cx+W/2-tot/2, ty=by+bh+15;
     txt(dc,a,sx,ty,sa.cx+4,18,RGB(170,170,176),fSmall,DT_LEFT);
     txt(dc,b,sx+sa.cx,ty,sb.cx+6,18,RGB(255,47,62),fSmall,DT_LEFT);
     rForgot={sx,ty,sx+tot,ty+18};}
    txt(dc,L"Thank you for trusting our system.",cx,y0+H-50,W,18,RGB(96,88,90),fSmall,DT_CENTER);
    txt(dc,LANGS[g_lang],lx+2,ly,lw-24,lh,RGB(200,200,206),fBold,DT_CENTER|DT_VCENTER);
}

// alpha mask = the rounded-card coverage (white inside, black outside), anti-aliased edges
static void drawCardMask(Graphics&gg){
    gg.SetSmoothingMode(SmoothingModeAntiAlias);
    int cx,W,y0,H; loginGeo(cx,W,y0,H);
    GraphicsPath card; roundPath(card,cx,y0,W-1,H-1,15);
    SolidBrush wb(Color(255,255,255,255)); gg.FillPath(&wb,&card);
}
static HBITMAP make32(HDC dc,int w,int h,void**bits){
    BITMAPINFO bi; ZeroMemory(&bi,sizeof(bi));
    bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=w;bi.bmiHeader.biHeight=-h;
    bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
    return CreateDIBSection(dc,&bi,DIB_RGB_COLORS,bits,0,0);
}
// ---------- render login as a per-pixel transparent (layered) window ----------
void renderLogin(HWND h){
    RECT wr; GetWindowRect(h,&wr);
    int w=wr.right-wr.left, hh=wr.bottom-wr.top; if(w<=0||hh<=0)return;
    HDC screen=GetDC(0);
    // 1) content, drawn opaque (RGB meaningful, alpha ignored)
    HDC cdc=CreateCompatibleDC(screen); void*cb=0; HBITMAP cbm=make32(cdc,w,hh,&cb);
    HGDIOBJ co=SelectObject(cdc,cbm);
    { RECT fr={0,0,w,hh}; HBRUSH blk=(HBRUSH)GetStockObject(BLACK_BRUSH); FillRect(cdc,&fr,blk); }
    drawLoginContent(cdc);
    // 2) geometric alpha mask (white card over black)
    HDC kdc=CreateCompatibleDC(screen); void*kb=0; HBITMAP kbm=make32(kdc,w,hh,&kb);
    HGDIOBJ ko=SelectObject(kdc,kbm);
    { Graphics gg(kdc); gg.Clear(Color(255,0,0,0)); drawCardMask(gg); }
    // 3) build premultiplied BGRA: alpha from mask, color from content
    BYTE* m=(BYTE*)cb; BYTE* k=(BYTE*)kb;
    for(int i=0;i<w*hh;i++){ int a=k[i*4]; // blue channel of white mask = coverage
        m[i*4+0]=(BYTE)(m[i*4+0]*a/255);
        m[i*4+1]=(BYTE)(m[i*4+1]*a/255);
        m[i*4+2]=(BYTE)(m[i*4+2]*a/255);
        m[i*4+3]=(BYTE)a; }
    POINT src={0,0},dst={wr.left,wr.top}; SIZE sz={w,hh};
    BLENDFUNCTION bf={AC_SRC_OVER,0,(BYTE)(g_fade*255/100),AC_SRC_ALPHA};
    UpdateLayeredWindow(h,screen,&dst,&sz,cdc,&src,0,&bf,ULW_ALPHA);
    SelectObject(cdc,co);DeleteObject(cbm);DeleteDC(cdc);
    SelectObject(kdc,ko);DeleteObject(kbm);DeleteDC(kdc);
    ReleaseDC(0,screen);
}

// ---------- paint dashboard ----------
void kpi(HDC dc,int x,int y,int w,int h,const wchar_t*lab,const wchar_t*val,const wchar_t*delta,BOOL up){
    fillRound(dc,x,y,w,h,13,C_PANEL);strokeRound(dc,x,y,w,h,13,C_LINE);
    txt(dc,lab,x+18,y+16,w-70,18,C_MUT,fSmall,DT_LEFT);
    fillRound(dc,x+w-50,y+15,34,34,9,RGB(32,16,19));
    txt(dc,L"\u20AC",x+w-50,y+15,34,34,C_RED,fH,DT_CENTER|DT_VCENTER);
    txt(dc,val,x+18,y+46,w-30,32,C_TXT,fKpi,DT_LEFT);
    txt(dc,delta,x+18,y+h-26,w-30,18,up?C_GREEN:RGB(255,90,103),fSmall,DT_LEFT);
}
void tableRow(HDC dc,int x,int y,int w,const wchar_t*id,const wchar_t*ini,const wchar_t*name,const wchar_t*svc,const wchar_t*date,const wchar_t*st,COLORREF stc,const wchar_t*amt){
    int c0=x+8, c1=x+110, c2=x+(int)(w*0.42), c3=x+(int)(w*0.60), c4=x+(int)(w*0.74);
    txt(dc,id,c0,y,100,38,C_MUT,fSmall,DT_LEFT|DT_VCENTER);
    // avatar
    fillRound(dc,c1,y+5,28,28,28,C_PANEL2);strokeRound(dc,c1,y+5,28,28,28,C_LINE);
    txt(dc,ini,c1,y+5,28,28,RGB(207,207,212),fSmall,DT_CENTER|DT_VCENTER);
    txt(dc,name,c1+36,y,c2-c1-40,38,C_TXT,fBold,DT_LEFT|DT_VCENTER);
    txt(dc,svc,c2,y,c3-c2,38,C_MUT,fBody,DT_LEFT|DT_VCENTER);
    txt(dc,date,c3,y,c4-c3,38,C_MUT,fSmall,DT_LEFT|DT_VCENTER);
    // chip
    SIZE sz;{HDC m=dc;HGDIOBJ of=SelectObject(m,fSmall);GetTextExtentPoint32W(m,st,(int)wcslen(st),&sz);SelectObject(m,of);}
    int cw2=sz.cx+22;
    COLORREF bgc = stc==C_GREEN?RGB(22,42,30):(stc==C_AMBER?RGB(42,34,14):RGB(44,20,22));
    fillRound(dc,c4,y+6,cw2,25,20,bgc);
    txt(dc,st,c4,y+6,cw2,25,stc,fSmall,DT_CENTER|DT_VCENTER);
    txt(dc,amt,x+w-110,y,100,38,C_TXT,fBold,DT_RIGHT|DT_VCENTER);
}
void paintDash(HDC dc,RECT cr){
    int cw=cr.right,ch=cr.bottom;
    HBRUSH bg=CreateSolidBrush(C_BG);FillRect(dc,&cr,bg);DeleteObject(bg);
    // ---- sidebar ----
    RECT sb={0,0,SIDEW,ch};HBRUSH sbr=CreateSolidBrush(C_SIDE);FillRect(dc,&sb,sbr);DeleteObject(sbr);
    {HPEN p=CreatePen(PS_SOLID,1,C_LINE);HGDIOBJ op=SelectObject(dc,p);MoveToEx(dc,SIDEW,0,0);LineTo(dc,SIDEW,ch);SelectObject(dc,op);DeleteObject(p);}
    drawLogo(dc,16,16,38);
    txt(dc,L"TMS",64,22,60,26,C_TXT,fBrand,DT_LEFT);
    txt(dc,L"Service's",108,22,120,26,C_RED,fBrand,DT_LEFT);
    {HPEN p=CreatePen(PS_SOLID,1,C_LINE);HGDIOBJ op=SelectObject(dc,p);MoveToEx(dc,14,62,0);LineTo(dc,SIDEW-14,62);SelectObject(dc,op);DeleteObject(p);}
    txt(dc,L"MENU",24,76,120,16,RGB(85,85,92),fSmall,DT_LEFT);
    int ny=100;
    for(int i=0;i<g_navCount;i++){
        if(i==5){txt(dc,L"SYSTÈME",24,ny+6,120,16,RGB(85,85,92),fSmall,DT_LEFT);ny+=28;}
        rNav[i]={14,ny,SIDEW-14,ny+40};
        if(i==g_nav){fillRound(dc,14,ny,SIDEW-28,40,9,RGB(36,14,17));
            HBRUSH rb=CreateSolidBrush(C_RED);RECT bar={14,ny+6,17,ny+34};FillRect(dc,&bar,rb);DeleteObject(rb);}
        txt(dc,NAVES[i],46,ny,SIDEW-70,40,i==g_nav?C_TXT:RGB(156,156,164),fNav,DT_LEFT|DT_VCENTER);
        if(i==1)txt(dc,L"142",0,ny,SIDEW-26,40,C_MUT,fSmall,DT_RIGHT|DT_VCENTER);
        if(i==3)txt(dc,L"8",0,ny,SIDEW-26,40,C_MUT,fSmall,DT_RIGHT|DT_VCENTER);
        ny+=42;
    }
    // ---- topbar ----
    RECT tb={SIDEW,0,cw,TOPH};HBRUSH tbr=CreateSolidBrush(RGB(14,14,16));FillRect(dc,&tb,tbr);DeleteObject(tbr);
    {HPEN p=CreatePen(PS_SOLID,1,C_LINE);HGDIOBJ op=SelectObject(dc,p);MoveToEx(dc,SIDEW,TOPH,0);LineTo(dc,cw,TOPH);SelectObject(dc,op);DeleteObject(p);}
    // user + logout
    int lx=cw-130; rLogout={lx,18,cw-24,46};
    fillRound(dc,lx,18,cw-24-lx,28,8,RGB(20,20,24));strokeRound(dc,lx,18,cw-24-lx,28,8,C_LINE);
    txt(dc,L"Déconnexion",lx,18,cw-24-lx,28,RGB(178,178,185),fSmall,DT_CENTER|DT_VCENTER);
    int ax=lx-150; fillRound(dc,ax,14,36,36,36,C_RED2);
    txt(dc,L"A",ax,14,36,36,RGB(255,255,255),fH,DT_CENTER|DT_VCENTER);
    txt(dc,L"admin",ax+44,14,110,18,C_TXT,fBold,DT_LEFT);
    txt(dc,L"Administrateur",ax+44,32,110,16,C_MUT,fSmall,DT_LEFT);

    // ---- content ----
    int px=SIDEW+28, py=TOPH+24, cwid=cw-px-28;
    txt(dc,NAVES[g_nav],px,py,400,30,C_TXT,fTitle,DT_LEFT);
    txt(dc,L"TMS  /  Aperçu",px,py+32,300,18,C_MUT,fSmall,DT_LEFT);
    // export + new btns
    int bw=160,bx=cw-28-bw; fillRound(dc,bx,py+2,bw,38,9,C_RED);
    txt(dc,L"+  Nouvelle commande",bx,py+2,bw,38,RGB(255,255,255),fBold,DT_CENTER|DT_VCENTER);
    int ex=bx-130; fillRound(dc,ex,py+2,120,38,9,C_PANEL);strokeRound(dc,ex,py+2,120,38,9,C_LINE);
    txt(dc,L"Exporter",ex,py+2,120,38,RGB(214,214,219),fBold,DT_CENTER|DT_VCENTER);

    if(g_nav!=0){ // other pages placeholder
        int yy=py+70; fillRound(dc,px,yy,cwid,ch-yy-30,13,C_PANEL);strokeRound(dc,px,yy,cwid,ch-yy-30,13,C_LINE);
        txt(dc,NAVES[g_nav],px,yy+((ch-yy-30)/2)-24,cwid,28,C_TXT,fH,DT_CENTER);
        txt(dc,L"Section prête à être développée.",px,yy+((ch-yy-30)/2)+6,cwid,20,C_MUT,fBody,DT_CENTER);
        return;
    }

    // KPIs
    int ky=py+58, kh=104, gap=16, kw=(cwid-gap*3)/4;
    kpi(dc,px,ky,kw,kh,L"Revenus (mois)",L"14 820 €",L"\u25B2 12,4%  vs mois dernier",TRUE);
    kpi(dc,px+(kw+gap),ky,kw,kh,L"Commandes",L"38",L"\u25B2 6,0%  cette semaine +9",TRUE);
    kpi(dc,px+(kw+gap)*2,ky,kw,kh,L"Nouveaux clients",L"24",L"\u25BC 3,1%  vs mois dernier",FALSE);
    kpi(dc,px+(kw+gap)*3,ky,kw,kh,L"Satisfaction",L"97,2%",L"\u25B2 1,8%  468 avis",TRUE);

    // chart + donut row
    int ry=ky+kh+18, rh=240;
    int chw=(int)(cwid*0.64), dnw=cwid-chw-gap;
    // chart box
    fillRound(dc,px,ry,chw,rh,13,C_PANEL);strokeRound(dc,px,ry,chw,rh,13,C_LINE);
    txt(dc,L"Revenus — 6 derniers mois",px+20,ry+16,300,20,C_TXT,fH,DT_LEFT);
    const wchar_t* months[6]={L"Juil",L"Août",L"Sept",L"Oct",L"Nov",L"Déc"};
    int vals[6]={48,62,55,74,68,92};
    int base=ry+rh-40, maxh=rh-90, bslot=(chw-60)/6;
    for(int i=0;i<6;i++){
        int bh=maxh*vals[i]/100; int bx2=px+30+bslot*i+bslot/2-16;
        COLORREF bc = (i==5)?C_RED:RGB(58,58,66);
        fillRound(dc,bx2,base-bh,32,bh,6,bc);
        txt(dc,months[i],px+30+bslot*i,base+6,bslot,16,C_MUT,fSmall,DT_CENTER);
    }
    // donut box
    int dx=px+chw+gap;
    fillRound(dc,dx,ry,dnw,rh,13,C_PANEL);strokeRound(dc,dx,ry,dnw,rh,13,C_LINE);
    txt(dc,L"Répartition services",dx+20,ry+16,dnw-30,20,C_TXT,fH,DT_LEFT);
    {Graphics gg(dc);gg.SetSmoothingMode(SmoothingModeAntiAlias);
     int dd=120,ox=dx+dnw/2-dd/2,oy=ry+48;
     struct{int pct;COLORREF c;}seg[4]={{42,C_RED},{26,C_AMBER},{20,C_BLUE},{12,RGB(42,42,48)}};
     float a=-90;
     for(int i=0;i<4;i++){float sw=seg[i].pct*3.6f;
        SolidBrush b(Color(255,GetRValue(seg[i].c),GetGValue(seg[i].c),GetBValue(seg[i].c)));
        gg.FillPie(&b,ox,oy,dd,dd,a,sw);a+=sw;}
     SolidBrush hole(Color(255,20,20,24));gg.FillEllipse(&hole,ox+34,oy+34,dd-68,dd-68);
    }
    const wchar_t*ln[4]={L"Dépannage",L"Entretien",L"Transport",L"Autres"};
    const wchar_t*lp[4]={L"42%",L"26%",L"20%",L"12%"};
    COLORREF lc[4]={C_RED,C_AMBER,C_BLUE,RGB(70,70,78)};
    int ly=ry+180;
    for(int i=0;i<4;i++){int yy=ly+((i%2)*22);int xx=dx+20+((i/2)*(dnw/2-10));
        fillRound(dc,xx,yy+4,10,10,3,lc[i]);
        txt(dc,ln[i],xx+16,yy,110,16,RGB(197,197,203),fSmall,DT_LEFT);
        txt(dc,lp[i],xx+16,yy,dnw/2-40,16,C_MUT,fSmall,DT_RIGHT);}

    // table box
    int ty=ry+rh+18; int th=ch-ty-30; if(th<200)th=200;
    fillRound(dc,px,ty,cwid,th,13,C_PANEL);strokeRound(dc,px,ty,cwid,th,13,C_LINE);
    txt(dc,L"Commandes récentes",px+20,ty+16,300,20,C_TXT,fH,DT_LEFT);
    txt(dc,L"Voir tout →",px,ty+16,cwid-20,20,C_MUT,fSmall,DT_RIGHT);
    int hx=px+20,hw=cwid-40,hy=ty+50;
    txt(dc,L"RÉF.",hx+8,hy,100,16,RGB(85,85,92),fSmall,DT_LEFT);
    txt(dc,L"CLIENT",hx+110,hy,120,16,RGB(85,85,92),fSmall,DT_LEFT);
    txt(dc,L"SERVICE",hx+(int)(hw*0.42),hy,100,16,RGB(85,85,92),fSmall,DT_LEFT);
    txt(dc,L"DATE",hx+(int)(hw*0.60),hy,80,16,RGB(85,85,92),fSmall,DT_LEFT);
    txt(dc,L"STATUT",hx+(int)(hw*0.74),hy,80,16,RGB(85,85,92),fSmall,DT_LEFT);
    txt(dc,L"MONTANT",hx,hy,hw,16,RGB(85,85,92),fSmall,DT_RIGHT);
    {HPEN p=CreatePen(PS_SOLID,1,C_LINE);HGDIOBJ op=SelectObject(dc,p);MoveToEx(dc,hx,hy+22,0);LineTo(dc,hx+hw,hy+22);SelectObject(dc,op);DeleteObject(p);}
    int row=hy+30;
    tableRow(dc,hx,row    ,hw,L"#TMS-1042",L"LM",L"Lucas Martin",L"Dépannage",L"28 déc. 2026",L"Payée",C_GREEN,L"320 €");
    tableRow(dc,hx,row+42 ,hw,L"#TMS-1041",L"SB",L"Sarah Benali",L"Entretien",L"27 déc. 2026",L"En cours",C_AMBER,L"145 €");
    tableRow(dc,hx,row+84 ,hw,L"#TMS-1040",L"KD",L"Karim Diallo",L"Transport",L"27 déc. 2026",L"Payée",C_GREEN,L"580 €");
    tableRow(dc,hx,row+126,hw,L"#TMS-1039",L"EP",L"Emma Petit",L"Dépannage",L"26 déc. 2026",L"Annulée",RGB(255,107,119),L"0 €");
}

// ---------- window mode ----------
// login = frameless rounded popup sized to the card; dashboard = normal framed window
void applyWindowMode(int dash){
    int sw=GetSystemMetrics(SM_CXSCREEN), sh=GetSystemMetrics(SM_CYSCREEN);
    LONG_PTR ex=GetWindowLongPtrW(g_hwnd,GWL_EXSTYLE);
    if(dash){
        SetWindowLongPtrW(g_hwnd,GWL_EXSTYLE,ex&~WS_EX_LAYERED);   // opaque normal window
        SetWindowLongPtrW(g_hwnd,GWL_STYLE,WS_OVERLAPPEDWINDOW);
        SetWindowRgn(g_hwnd,NULL,TRUE);
        int w=1180,h=760;
        SetWindowPos(g_hwnd,0,(sw-w)/2,(sh-h)/2,w,h,SWP_FRAMECHANGED|SWP_NOZORDER);
        ShowWindow(g_hwnd,SW_SHOW);InvalidateRect(g_hwnd,0,TRUE);
    }else{
        SetWindowLongPtrW(g_hwnd,GWL_EXSTYLE,ex|WS_EX_LAYERED);    // per-pixel transparency
        SetWindowLongPtrW(g_hwnd,GWL_STYLE,WS_POPUP);
        SetWindowRgn(g_hwnd,NULL,TRUE);
        int w=LG_W+2*MARGIN,h=LG_H+2*MARGIN;
        SetWindowPos(g_hwnd,0,(sw-w)/2,(sh-h)/2,w,h,SWP_FRAMECHANGED|SWP_NOZORDER);
        ShowWindow(g_hwnd,SW_SHOW);
        renderLogin(g_hwnd);
        SetForegroundWindow(g_hwnd);SetFocus(g_hwnd);
    }
}

// ---------- login flow ----------
void startFadeIn(){            // animate card appearance (layered alpha)
    g_fade=0; g_focus=1; g_caret=1;
    SetTimer(g_hwnd,T_FADE,15,0);
    SetTimer(g_hwnd,T_CARET,520,0);
    renderLogin(g_hwnd);
}
void validateLogin(){         // real credential check (unchanged auth logic)
    if(wcscmp(g_email,L"admin")==0 && wcscmp(g_pass,L"azerty123")==0){
        g_screen=1;g_focus=0;KillTimer(g_hwnd,T_CARET);
        g_pass[0]=0;g_pwLen=0;
        applyWindowMode(1);
    }else{
        MessageBoxW(g_hwnd,L"Identifiants incorrects.",L"Connexion",MB_OK|MB_ICONERROR);
        renderLogin(g_hwnd);
    }
}
void tryLogin(){              // trigger: show loading, then validate
    if(g_loading)return;
    g_loading=1;g_spin=0;
    SetTimer(g_hwnd,T_LOAD,110,0);
    renderLogin(g_hwnd);
}
void doLogout(){
    g_screen=0;g_nav=0;g_loading=0;
    g_pass[0]=0;g_pwLen=0;
    applyWindowMode(0);
    startFadeIn();
}

LRESULT CALLBACK WndProc(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_TIMER:
        if(w==T_FADE){ g_fade+=8;
            if(g_fade>=100){g_fade=100;KillTimer(h,T_FADE);}
            if(g_screen==0)renderLogin(h);
        }else if(w==T_LOAD){ g_spin++;
            if(g_spin>=6){KillTimer(h,T_LOAD);g_loading=0;validateLogin();}
            else renderLogin(h);
        }else if(w==T_CARET){ g_caret=!g_caret; if(g_screen==0&&g_focus)renderLogin(h); }
        return 0;
    case WM_CHAR:
        if(g_screen==0 && g_focus && !g_loading){
            wchar_t c=(wchar_t)w;
            wchar_t* buf=(g_focus==1)?g_email:g_pass; int* len=(g_focus==1)?&g_emLen:&g_pwLen;
            if(c==8){ if(*len>0){buf[--(*len)]=0;} }           // backspace
            else if(c==9){ g_focus=(g_focus==1)?2:1; g_caret=1; } // tab
            else if(c==13){ tryLogin(); return 0; }            // enter
            else if(c>=32 && *len<127){ buf[(*len)++]=c; buf[*len]=0; }
            g_caret=1; renderLogin(h);
        }
        return 0;
    case WM_NCHITTEST:{
        // frameless login: drag by the top strip of the card (above the fields, not on buttons)
        if(g_screen==0){POINT pt={GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&pt);
            if(pt.y<MARGIN+70 && !PtInRect(&rClose,pt) && !PtInRect(&rMin,pt)
               && !PtInRect(&rEmail,pt) && !PtInRect(&rPass,pt)) return HTCAPTION;}
        return HTCLIENT;}
    case WM_MOUSEMOVE:{
        if(g_screen==0){POINT pt={GET_X_LPARAM(l),GET_Y_LPARAM(l)};
            int hv=PtInRect(&rLoginBtn,pt)?1:0;
            BOOL hand=hv||PtInRect(&rLang,pt)||PtInRect(&rForgot,pt)||PtInRect(&rClose,pt)||PtInRect(&rMin,pt);
            SetCursor(LoadCursor(0,hand?IDC_HAND:IDC_ARROW));
            if(hv!=g_hoverLogin){g_hoverLogin=hv;renderLogin(h);}}
        return 0;}
    case WM_LBUTTONDOWN:{
        int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l);POINT pt={x,y};
        if(g_screen==0){
            if(PtInRect(&rClose,pt)){DestroyWindow(h);return 0;}
            if(PtInRect(&rMin,pt)){ShowWindow(h,SW_MINIMIZE);return 0;}
            if(g_fade<100)return 0;
            if(PtInRect(&rEmail,pt)){g_focus=1;g_caret=1;renderLogin(h);}
            else if(PtInRect(&rPass,pt)){g_focus=2;g_caret=1;renderLogin(h);}
            else if(PtInRect(&rLoginBtn,pt)){tryLogin();}
            else if(PtInRect(&rLang,pt)){g_lang=(g_lang+1)%4;renderLogin(h);}
            else if(PtInRect(&rForgot,pt)){ShellExecuteW(h,L"open",L"https://discord.gg/tmservice",0,0,SW_SHOWNORMAL);}
        }
        else{
            if(PtInRect(&rLogout,pt)){doLogout();return 0;}
            for(int i=0;i<g_navCount;i++)if(PtInRect(&rNav[i],pt)){g_nav=i;InvalidateRect(h,0,TRUE);break;}
        }
        return 0;}
    case WM_KEYDOWN:
        if(w==VK_RETURN && g_screen==0 && !g_loading)tryLogin();
        return 0;
    case WM_SIZE:
        if(g_screen==1)InvalidateRect(h,0,TRUE);
        return 0;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
        PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);
        if(g_screen==1){ RECT cr;GetClientRect(h,&cr);
            HDC mem=CreateCompatibleDC(dc);HBITMAP bm=CreateCompatibleBitmap(dc,cr.right,cr.bottom);
            HGDIOBJ ob=SelectObject(mem,bm);SetBkMode(mem,TRANSPARENT);
            paintDash(mem,cr);
            BitBlt(dc,0,0,cr.right,cr.bottom,mem,0,0,SRCCOPY);
            SelectObject(mem,ob);DeleteObject(bm);DeleteDC(mem); }
        EndPaint(h,&ps);return 0;}
    case WM_DESTROY:PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
int WINAPI WinMain(HINSTANCE hi,HINSTANCE,LPSTR,int){
    g_hInst=hi;
    GdiplusStartupInput gi;GdiplusStartup(&g_gdiToken,&gi,0);
    loadLogo();
    fTitle=mkFont(22,FW_BOLD);fH=mkFont(15,FW_BOLD);fBody=mkFont(14,FW_NORMAL);
    fBold=mkFont(13,FW_SEMIBOLD);fSmall=mkFont(12,FW_SEMIBOLD);fKpi=mkFont(26,FW_BOLD);
    fBrand=mkFont(16,FW_BOLD);fNav=mkFont(14,FW_SEMIBOLD);
    // GDI+ fonts for the layered login (pixel units)
    gfBody =new Gdiplus::Font(L"Segoe UI",14,FontStyleRegular,UnitPixel);
    gfBold =new Gdiplus::Font(L"Segoe UI",13,FontStyleBold,   UnitPixel);
    gfSmall=new Gdiplus::Font(L"Segoe UI",12,FontStyleBold,   UnitPixel);
    gfBtn  =new Gdiplus::Font(L"Segoe UI",15,FontStyleBold,   UnitPixel);

    WNDCLASSW wc={};wc.lpfnWndProc=WndProc;wc.hInstance=hi;wc.lpszClassName=L"TMSPanel";
    wc.hCursor=LoadCursor(0,IDC_ARROW);wc.hbrBackground=0;
    wc.hIcon=LoadIconW(hi,MAKEINTRESOURCEW(1));
    RegisterClassW(&wc);

    g_hwnd=CreateWindowExW(WS_EX_LAYERED,L"TMSPanel",L"TMS Service's",WS_POPUP,
        CW_USEDEFAULT,CW_USEDEFAULT,LG_W+2*MARGIN,LG_H+2*MARGIN,0,0,hi,0);

    applyWindowMode(0);   // transparent (layered) frameless popup for the login
    startFadeIn();        // animate the login card on launch

    MSG msg;while(GetMessage(&msg,0,0,0)){TranslateMessage(&msg);DispatchMessage(&msg);}
    GdiplusShutdown(g_gdiToken);
    return 0;
}
