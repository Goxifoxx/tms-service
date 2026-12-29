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
#define ID_EMAIL 101
#define ID_PASS  102
#define T_FADE 1
#define T_LOAD 2
HBRUSH g_brEdit;          // edit bg brush
HFONT fTitle,fH,fBody,fBold,fSmall,fKpi,fBrand,fNav;

// clickable rects
RECT rLoginBtn, rLogout, rNav[6];
int  g_navCount = 6;
const wchar_t* NAVES[6] = {L"Tableau de bord",L"Clients",L"Services",L"Commandes",L"Factures",L"Paramètres"};
RECT rLang, rForgot, rClose, rMin; int g_lang=0;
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

// ---------- login geometry (shared by paint + edits) ----------
#define LG_W 510
#define LG_H 415
#define FLD_H 38
#define BTN_H 37
static void loginGeo(int cw,int ch,int&cx,int&W,int&y0,int&H){
    // frameless popup: the card fills the whole client area
    cx=0; W=cw; y0=0; H=ch;
}
static void roundPath(GraphicsPath&p,int x,int y,int w,int h,int r){
    p.AddArc(x,y,r,r,180,90);p.AddArc(x+w-r,y,r,r,270,90);
    p.AddArc(x+w-r,y+h-r,r,r,0,90);p.AddArc(x,y+h-r,r,r,90,90);p.CloseFigure();
}
// field box metrics (width ~368) and tops
static void fieldMetrics(int cx,int W,int&fx,int&fw){ fw=imin(368,W-80); fx=cx+(W-fw)/2; }
static int fieldTop(int y0,int i){return y0+124+i*50;}

// ---------- login edit styling ----------
void placeLoginEdits(int cw,int ch){
    int cx,W,y0,H; loginGeo(cw,ch,cx,W,y0,H);
    int fx,fw; fieldMetrics(cx,W,fx,fw);
    int ex=fx+15, ew=fw-15-42, eh=20;
    MoveWindow(g_edEmail,ex,fieldTop(y0,0)+(FLD_H-eh)/2,ew,eh,TRUE);
    MoveWindow(g_edPass ,ex,fieldTop(y0,1)+(FLD_H-eh)/2,ew,eh,TRUE);
}

// ---------- small vector icons (muted) ----------
static void iconUser(HDC dc,int x,int y){
    Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
    Pen p(Color(255,150,140,145),1.8f);
    g.DrawEllipse(&p,x+5,y+1,8,8);
    GraphicsPath gp;gp.AddArc(x+1,y+11,16,14,180,180);g.DrawPath(&p,&gp);
}
static void iconLock(HDC dc,int x,int y){
    Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
    Pen p(Color(255,150,140,145),1.8f);
    g.DrawArc(&p,x+4,y,10,12,180,180);
    SolidBrush b(Color(255,150,140,145));g.FillRectangle(&b,x+2,y+7,14,11);
}

// ---------- paint login ----------
void paintLogin(HDC dc,RECT cr){
    int cw=cr.right,ch=cr.bottom;
    int cx,W,y0,H; loginGeo(cw,ch,cx,W,y0,H);
    // card fills the whole (frameless, rounded) window: bordeaux top -> near black bottom
    {Graphics gg(dc);gg.SetSmoothingMode(SmoothingModeAntiAlias);
     GraphicsPath card; roundPath(card,cx,y0,W-1,H-1,15);
     LinearGradientBrush cg(Point(cx,y0),Point(cx,y0+H),Color(255,46,18,24),Color(255,14,10,11));
     gg.FillPath(&cg,&card);
     Pen bd(Color(40,255,255,255),1); gg.DrawPath(&bd,&card);
    }
    // window controls (minimize / close) top-right
    rMin  ={cx+W-56,8,cx+W-34,28};
    rClose={cx+W-30,8,cx+W-8 ,28};
    {Graphics gg(dc);gg.SetSmoothingMode(SmoothingModeAntiAlias);
     Pen mp(Color(255,180,172,176),1.6f);mp.SetStartCap(LineCapRound);mp.SetEndCap(LineCapRound);
     gg.DrawLine(&mp,cx+W-52,19,cx+W-40,19);                                   // minimize
     Color xc=Color(255,220,120,126);Pen xp(xc,1.6f);xp.SetStartCap(LineCapRound);xp.SetEndCap(LineCapRound);
     gg.DrawLine(&xp,cx+W-26,12,cx+W-14,24);gg.DrawLine(&xp,cx+W-26,24,cx+W-14,12);} // close
    // logo + subtitle
    drawLogo(dc,cx+W/2-25,y0+24,50);
    txt(dc,L"Please enter your credentials to continue.",cx,y0+84,W,22,C_TXT,fBold,DT_CENTER);
    // fields
    int fx,fw; fieldMetrics(cx,W,fx,fw); int fh=FLD_H;
    for(int i=0;i<2;i++){
        int ft=fieldTop(y0,i);
        Graphics gg(dc);gg.SetSmoothingMode(SmoothingModeAntiAlias);
        GraphicsPath fp; roundPath(fp,fx,ft,fw,fh,9);
        SolidBrush fb(Color(255,20,14,16)); gg.FillPath(&fb,&fp);
        if(g_focus==i+1){ Pen fpn(Color(255,196,40,52),1.4f); gg.DrawPath(&fpn,&fp); }
        else { Pen fpn(Color(255,52,48,50),1); gg.DrawPath(&fpn,&fp); }
    }
    iconUser(dc,fx+fw-30,fieldTop(y0,0)+(fh-20)/2);
    iconLock(dc,fx+fw-30,fieldTop(y0,1)+(fh-20)/2);
    // login button
    int by=fieldTop(y0,1)+fh+18, bh=BTN_H;
    rLoginBtn={fx,by,fx+fw,by+bh};
    {Graphics gg(dc);gg.SetSmoothingMode(SmoothingModeAntiAlias);
     GraphicsPath bp; roundPath(bp,fx,by,fw,bh,8);
     LinearGradientBrush bg(Point(fx,by),Point(fx,by+bh),
        g_hoverLogin?Color(255,112,22,30):Color(255,90,18,24),
        g_hoverLogin?Color(255,72,14,18):Color(255,52,10,14));
     gg.FillPath(&bg,&bp);
     Pen bpn(Color(255,74,24,30),1); gg.DrawPath(&bpn,&bp);}
    if(g_loading){
        Graphics gg(dc);gg.SetSmoothingMode(SmoothingModeAntiAlias);
        Pen sp(Color(255,235,235,235),3);sp.SetStartCap(LineCapRound);sp.SetEndCap(LineCapRound);
        gg.DrawArc(&sp,fx+fw/2-54,by+bh/2-8,16,16,(REAL)(g_spin*55),270);
        txt(dc,L"Connexion...",fx+18,by,fw,bh,RGB(240,240,240),fH,DT_CENTER|DT_VCENTER);
    } else {
        SIZE s;{HGDIOBJ of=SelectObject(dc,fH);GetTextExtentPoint32W(dc,L"Login",5,&s);SelectObject(dc,of);}
        int tot=s.cx+24, sx=fx+fw/2-tot/2;
        txt(dc,L"\u2192",sx,by,20,bh,C_RED,fH,DT_LEFT|DT_VCENTER);
        txt(dc,L"Login",sx+26,by,s.cx+12,bh,RGB(245,245,245),fH,DT_LEFT|DT_VCENTER);
    }
    // forgot password (grey label + red address)
    {const wchar_t*a=L"Forgot password?  ";const wchar_t*b=L"discord.gg/tmservice";
     SIZE sa,sb;HGDIOBJ of=SelectObject(dc,fSmall);
     GetTextExtentPoint32W(dc,a,(int)wcslen(a),&sa);GetTextExtentPoint32W(dc,b,(int)wcslen(b),&sb);
     SelectObject(dc,of);
     int tot=sa.cx+sb.cx, sx=cx+W/2-tot/2, ty=by+bh+15;
     txt(dc,a,sx,ty,sa.cx+4,18,RGB(170,170,176),fSmall,DT_LEFT);
     txt(dc,b,sx+sa.cx,ty,sb.cx+6,18,C_RED,fSmall,DT_LEFT);
     rForgot={sx,ty,sx+tot,ty+18};}
    txt(dc,L"Thank you for trusting our system.",cx,y0+H-52,W,18,RGB(96,88,90),fSmall,DT_CENTER);
    // language selector (bottom-right)
    int lw=116,lh=32,lx=cx+W-lw-18,ly=y0+H-lh-14;
    rLang={lx,ly,lx+lw,ly+lh};
    {Graphics gg(dc);gg.SetSmoothingMode(SmoothingModeAntiAlias);
     GraphicsPath p2; roundPath(p2,lx,ly,lw,lh,8);
     SolidBrush pg(Color(255,28,28,31));gg.FillPath(&pg,&p2);
     Pen pn(Color(255,56,56,62),1);gg.DrawPath(&pn,&p2);
     SolidBrush tb(Color(255,150,150,156));
     PointF tri[3]={{(REAL)(lx+lw-22),(REAL)(ly+lh/2-2)},{(REAL)(lx+lw-12),(REAL)(ly+lh/2-2)},{(REAL)(lx+lw-17),(REAL)(ly+lh/2+3)}};
     gg.FillPolygon(&tb,tri,3);}
    txt(dc,LANGS[g_lang],lx+2,ly,lw-24,lh,RGB(200,200,206),fBold,DT_CENTER|DT_VCENTER);
    // fade-in overlay
    if(g_fade<100){Graphics gg(dc);
        SolidBrush ov(Color((BYTE)((100-g_fade)*255/100),8,8,9));
        gg.FillRectangle(&ov,0,0,cw,ch);}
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
    if(dash){
        SetWindowLongPtrW(g_hwnd,GWL_STYLE,WS_OVERLAPPEDWINDOW);
        SetWindowRgn(g_hwnd,NULL,TRUE);
        int w=1180,h=760;
        SetWindowPos(g_hwnd,0,(sw-w)/2,(sh-h)/2,w,h,SWP_FRAMECHANGED|SWP_NOZORDER);
    }else{
        SetWindowLongPtrW(g_hwnd,GWL_STYLE,WS_POPUP);
        int w=LG_W,h=LG_H;
        SetWindowPos(g_hwnd,0,(sw-w)/2,(sh-h)/2,w,h,SWP_FRAMECHANGED|SWP_NOZORDER);
        HRGN rg=CreateRoundRectRgn(0,0,w+1,h+1,16,16);SetWindowRgn(g_hwnd,rg,TRUE);
    }
    ShowWindow(g_hwnd,SW_SHOW);
}

// ---------- login flow ----------
void startFadeIn(){            // animate card appearance
    g_fade=0;
    ShowWindow(g_edEmail,SW_HIDE);ShowWindow(g_edPass,SW_HIDE);
    SetTimer(g_hwnd,T_FADE,15,0);
}
void validateLogin(){         // real credential check (unchanged auth logic)
    wchar_t e[128],p[128];
    GetWindowTextW(g_edEmail,e,128);GetWindowTextW(g_edPass,p,128);
    if(wcscmp(e,L"admin")==0 && wcscmp(p,L"azerty123")==0){
        g_screen=1;g_focus=0;ShowWindow(g_edEmail,SW_HIDE);ShowWindow(g_edPass,SW_HIDE);
        SetWindowTextW(g_edPass,L"");applyWindowMode(1);InvalidateRect(g_hwnd,0,TRUE);
    }else{
        MessageBoxW(g_hwnd,L"Identifiants incorrects.",L"Connexion",MB_OK|MB_ICONERROR);
    }
}
void tryLogin(){              // trigger: show loading, then validate
    if(g_loading)return;
    g_loading=1;g_spin=0;
    SetTimer(g_hwnd,T_LOAD,110,0);
    InvalidateRect(g_hwnd,0,FALSE);
}
void doLogout(){
    g_screen=0;g_nav=0;g_loading=0;SetWindowTextW(g_edPass,L"");
    applyWindowMode(0);
    RECT cr;GetClientRect(g_hwnd,&cr);placeLoginEdits(cr.right,cr.bottom);
    startFadeIn();
    InvalidateRect(g_hwnd,0,TRUE);
}

LRESULT CALLBACK WndProc(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case WM_CTLCOLOREDIT:{
        HDC dc=(HDC)w;SetTextColor(dc,C_TXT);SetBkColor(dc,RGB(26,15,18));
        return (LRESULT)g_brEdit;}
    case WM_COMMAND:
        if(HIWORD(w)==EN_SETFOCUS){g_focus=(LOWORD(w)==ID_EMAIL)?1:2;InvalidateRect(h,0,FALSE);}
        else if(HIWORD(w)==EN_KILLFOCUS){g_focus=0;InvalidateRect(h,0,FALSE);}
        return 0;
    case WM_TIMER:
        if(w==T_FADE){ g_fade+=8;
            if(g_fade>=100){g_fade=100;KillTimer(h,T_FADE);
                if(g_screen==0){ShowWindow(g_edEmail,SW_SHOW);ShowWindow(g_edPass,SW_SHOW);
                    RECT cr;GetClientRect(h,&cr);placeLoginEdits(cr.right,cr.bottom);SetFocus(g_edEmail);}}
            InvalidateRect(h,0,FALSE);
        }else if(w==T_LOAD){ g_spin++;
            if(g_spin>=6){KillTimer(h,T_LOAD);g_loading=0;validateLogin();}
            else InvalidateRect(h,0,FALSE);
        }
        return 0;
    case WM_SIZE:
        if(g_screen==0 && g_fade>=100)placeLoginEdits(LOWORD(l),HIWORD(l));
        InvalidateRect(h,0,TRUE);return 0;
    case WM_NCHITTEST:{
        // frameless login: drag by the top strip of the card (above the fields, not on buttons)
        if(g_screen==0){POINT pt={GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&pt);
            if(pt.y<70 && !PtInRect(&rClose,pt) && !PtInRect(&rMin,pt)) return HTCAPTION;}
        return HTCLIENT;}
    case WM_MOUSEMOVE:{
        if(g_screen==0){POINT pt={GET_X_LPARAM(l),GET_Y_LPARAM(l)};
            int hv=PtInRect(&rLoginBtn,pt)?1:0;
            BOOL hand=hv||PtInRect(&rLang,pt)||PtInRect(&rForgot,pt)||PtInRect(&rClose,pt)||PtInRect(&rMin,pt);
            SetCursor(LoadCursor(0,hand?IDC_HAND:IDC_ARROW));
            if(hv!=g_hoverLogin){g_hoverLogin=hv;InvalidateRect(h,0,FALSE);}}
        return 0;}
    case WM_LBUTTONDOWN:{
        int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l);POINT pt={x,y};
        if(g_screen==0){
            if(PtInRect(&rClose,pt)){DestroyWindow(h);return 0;}
            if(PtInRect(&rMin,pt)){ShowWindow(h,SW_MINIMIZE);return 0;}
            if(g_fade<100)return 0;
            if(PtInRect(&rLoginBtn,pt)){tryLogin();}
            else if(PtInRect(&rLang,pt)){g_lang=(g_lang+1)%4;InvalidateRect(h,0,FALSE);}
            else if(PtInRect(&rForgot,pt)){ShellExecuteW(h,L"open",L"https://discord.gg/tmservice",0,0,SW_SHOWNORMAL);}
        }
        else{
            if(PtInRect(&rLogout,pt)){doLogout();return 0;}
            for(int i=0;i<g_navCount;i++)if(PtInRect(&rNav[i],pt)){g_nav=i;InvalidateRect(h,0,TRUE);break;}
        }
        return 0;}
    case WM_KEYDOWN:
        if(w==VK_RETURN && g_screen==0)tryLogin();
        return 0;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{
        PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);RECT cr;GetClientRect(h,&cr);
        HDC mem=CreateCompatibleDC(dc);HBITMAP bm=CreateCompatibleBitmap(dc,cr.right,cr.bottom);
        HGDIOBJ ob=SelectObject(mem,bm);SetBkMode(mem,TRANSPARENT);
        if(g_screen==0)paintLogin(mem,cr);else paintDash(mem,cr);
        BitBlt(dc,0,0,cr.right,cr.bottom,mem,0,0,SRCCOPY);
        SelectObject(mem,ob);DeleteObject(bm);DeleteDC(mem);EndPaint(h,&ps);return 0;}
    case WM_DESTROY:PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(h,m,w,l);
}

// subclass edits to catch Enter
WNDPROC g_oldEdit;
LRESULT CALLBACK EditProc(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_KEYDOWN && w==VK_RETURN){tryLogin();return 0;}
    if(m==WM_CHAR && w==VK_RETURN)return 0;
    return CallWindowProcW(g_oldEdit,h,m,w,l);
}

int WINAPI WinMain(HINSTANCE hi,HINSTANCE,LPSTR,int){
    g_hInst=hi;
    GdiplusStartupInput gi;GdiplusStartup(&g_gdiToken,&gi,0);
    loadLogo();
    fTitle=mkFont(22,FW_BOLD);fH=mkFont(15,FW_BOLD);fBody=mkFont(14,FW_NORMAL);
    fBold=mkFont(13,FW_SEMIBOLD);fSmall=mkFont(12,FW_SEMIBOLD);fKpi=mkFont(26,FW_BOLD);
    fBrand=mkFont(16,FW_BOLD);fNav=mkFont(14,FW_SEMIBOLD);
    g_brEdit=CreateSolidBrush(RGB(26,15,18));

    WNDCLASSW wc={};wc.lpfnWndProc=WndProc;wc.hInstance=hi;wc.lpszClassName=L"TMSPanel";
    wc.hCursor=LoadCursor(0,IDC_ARROW);wc.hbrBackground=0;
    wc.hIcon=LoadIconW(hi,MAKEINTRESOURCEW(1));
    RegisterClassW(&wc);

    g_hwnd=CreateWindowW(L"TMSPanel",L"TMS Service's",WS_POPUP,
        CW_USEDEFAULT,CW_USEDEFAULT,LG_W,LG_H,0,0,hi,0);

    g_edEmail=CreateWindowW(L"EDIT",L"",WS_CHILD|WS_VISIBLE|ES_AUTOHSCROLL,0,0,10,10,g_hwnd,(HMENU)ID_EMAIL,hi,0);
    g_edPass =CreateWindowW(L"EDIT",L"",WS_CHILD|WS_VISIBLE|ES_PASSWORD|ES_AUTOHSCROLL,0,0,10,10,g_hwnd,(HMENU)ID_PASS,hi,0);
    SendMessageW(g_edEmail,WM_SETFONT,(WPARAM)fBody,TRUE);
    SendMessageW(g_edPass ,WM_SETFONT,(WPARAM)fBody,TRUE);
    SendMessageW(g_edEmail,EM_SETCUEBANNER,TRUE,(LPARAM)L" Email");
    SendMessageW(g_edPass ,EM_SETCUEBANNER,TRUE,(LPARAM)L" Password");
    g_oldEdit=(WNDPROC)SetWindowLongPtrW(g_edEmail,GWLP_WNDPROC,(LONG_PTR)EditProc);
    SetWindowLongPtrW(g_edPass,GWLP_WNDPROC,(LONG_PTR)EditProc);

    applyWindowMode(0);   // frameless rounded popup for the login
    RECT cr;GetClientRect(g_hwnd,&cr);placeLoginEdits(cr.right,cr.bottom);
    UpdateWindow(g_hwnd);
    startFadeIn();   // animate the login card on launch

    MSG msg;while(GetMessage(&msg,0,0,0)){TranslateMessage(&msg);DispatchMessage(&msg);}
    GdiplusShutdown(g_gdiToken);
    return 0;
}
