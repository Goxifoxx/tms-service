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
#include <iphlpapi.h>
#include <winioctl.h>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cwctype>
using namespace Gdiplus;
static inline int imin(int a,int b){return a<b?a:b;}

#pragma comment(lib,"gdiplus.lib")
#pragma comment(lib,"msimg32.lib")
#pragma comment(lib,"iphlpapi.lib")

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
#define NAVN 10
#define NAV_HW0 4   // first Hardware Tools index
RECT rLoginBtn, rLogout, rNav[NAVN];
int  g_navCount = NAVN;
const wchar_t* NAVES[NAVN] = {
    L"Tableau de bord",L"Clients",L"Services",L"Commandes",            // MENU PRINCIPAL (0-3)
    L"Serial Checker",L"ASUS",L"ASRock",L"Gigabyte",L"MSI",L"MAC Address" // HARDWARE TOOLS (4-9)
};
RECT rLang, rForgot, rClose, rMin, rEmail, rPass; int g_lang=0;
// dashboard frameless window controls
RECT rWMin, rWMax, rWClose; int g_max=0; // g_max: maximized state
int g_navHover=-1;          // sidebar hover index
// ---- real hardware/system info (read-only, filled once) ----
struct HWInfo{
    std::wstring osName, build, host, user, cpu, ram, machineGuid, volC;
    std::wstring sysMfr, sysProd, boardMfr, boardProd, boardVer, biosVendor, biosVer, biosDate;
    std::vector<std::wstring> macDesc, macAddr, macTransport;
    // Serial Checker (bat-style) extras
    std::vector<std::wstring> diskModel, diskSerial;
    std::wstring chassisSerial, smbiosUUID, cpuSerial;
    bool ready=false;
} g_hw;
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

// ---------- real hardware/system info (read-only) ----------
static std::wstring regStr(HKEY root,const wchar_t*sub,const wchar_t*val){
    HKEY k; std::wstring r=L"\u2014"; // em dash = unavailable
    if(RegOpenKeyExW(root,sub,0,KEY_READ|KEY_WOW64_64KEY,&k)==ERROR_SUCCESS){
        wchar_t buf[1024]; DWORD sz=sizeof(buf), t=0;
        if(RegQueryValueExW(k,val,0,&t,(LPBYTE)buf,&sz)==ERROR_SUCCESS && (t==REG_SZ||t==REG_EXPAND_SZ)){
            int n=(int)(sz/2); if(n>1023)n=1023; buf[n]=0; if(buf[0]) r=buf; }
        RegCloseKey(k);
    }
    return r;
}
static std::wstring trimws(std::wstring s){
    size_t a=s.find_first_not_of(L" \t"); size_t b=s.find_last_not_of(L" \t");
    if(a==std::wstring::npos) return L"\u2014"; return s.substr(a,b-a+1);
}
static std::wstring a2w(const char*s){ if(!s||!*s)return L""; wchar_t b[512]; MultiByteToWideChar(CP_ACP,0,s,-1,b,512); return b; }
// physical disks: model + serial via IOCTL_STORAGE_QUERY_PROPERTY (no admin needed)
static void getDisks(){
    for(int n=0;n<8;n++){
        wchar_t path[32]; swprintf(path,32,L"\\\\.\\PhysicalDrive%d",n);
        HANDLE h=CreateFileW(path,0,FILE_SHARE_READ|FILE_SHARE_WRITE,0,OPEN_EXISTING,0,0);
        if(h==INVALID_HANDLE_VALUE) continue;
        STORAGE_PROPERTY_QUERY q; ZeroMemory(&q,sizeof(q)); q.PropertyId=StorageDeviceProperty; q.QueryType=PropertyStandardQuery;
        STORAGE_DESCRIPTOR_HEADER hd; DWORD br=0;
        if(DeviceIoControl(h,IOCTL_STORAGE_QUERY_PROPERTY,&q,sizeof(q),&hd,sizeof(hd),&br,0) && hd.Size){
            std::vector<BYTE> buf(hd.Size);
            if(DeviceIoControl(h,IOCTL_STORAGE_QUERY_PROPERTY,&q,sizeof(q),buf.data(),hd.Size,&br,0)){
                STORAGE_DEVICE_DESCRIPTOR* d=(STORAGE_DEVICE_DESCRIPTOR*)buf.data();
                std::wstring model = d->ProductIdOffset? trimws(a2w((char*)buf.data()+d->ProductIdOffset)) : L"\u2014";
                std::wstring ser   = d->SerialNumberOffset? trimws(a2w((char*)buf.data()+d->SerialNumberOffset)) : L"\u2014";
                if(model.empty())model=L"\u2014"; if(ser.empty())ser=L"\u2014";
                g_hw.diskModel.push_back(model); g_hw.diskSerial.push_back(ser);
            }
        }
        CloseHandle(h);
    }
}
// SMBIOS string by index inside one structure
static std::wstring smbStr(const BYTE* s,int flen,int idx){
    if(idx<=0) return L"\u2014"; const char* p=(const char*)s+flen;
    for(int i=1;;i++){ if(*p==0) return L"\u2014"; if(i==idx){std::wstring r=trimws(a2w(p)); return r.empty()?L"\u2014":r;} while(*p)p++; p++; }
}
// parse SMBIOS firmware table: baseboard serial (CHASSIS), system UUID (SMBIOS), cpu serial (CPU)
static void parseSMBIOS(){
    DWORD sz=GetSystemFirmwareTable('RSMB',0,0,0); if(!sz) return;
    std::vector<BYTE> raw(sz); if(GetSystemFirmwareTable('RSMB',0,raw.data(),sz)!=sz) return;
    if(sz<8) return; BYTE* t=raw.data()+8; BYTE* end=raw.data()+sz;
    while(t+4<=end){ BYTE type=t[0], len=t[1]; if(len<4) break;
        BYTE* str=t+len; while(str+1<end && !(str[0]==0&&str[1]==0)) str++; str+=2;
        if(type==1 && len>=0x19){ BYTE* u=t+8;
            wchar_t b[48]; swprintf(b,48,L"%02X%02X%02X%02X-%02X%02X-%02X%02X-%02X%02X-%02X%02X%02X%02X%02X%02X",
                u[3],u[2],u[1],u[0],u[5],u[4],u[7],u[6],u[8],u[9],u[10],u[11],u[12],u[13],u[14],u[15]);
            g_hw.smbiosUUID=b; }
        if(type==2 && len>=0x08) g_hw.chassisSerial=smbStr(t,len,t[0x07]);
        if(type==4 && len>=0x21) g_hw.cpuSerial=smbStr(t,len,t[0x20]);
        t=str;
    }
}
void loadHWInfo(){
    if(g_hw.ready) return;
    const wchar_t* BIOS=L"HARDWARE\\DESCRIPTION\\System\\BIOS";
    g_hw.osName   = regStr(HKEY_LOCAL_MACHINE,L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",L"ProductName");
    g_hw.build    = regStr(HKEY_LOCAL_MACHINE,L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",L"CurrentBuild");
    g_hw.cpu      = trimws(regStr(HKEY_LOCAL_MACHINE,L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",L"ProcessorNameString"));
    g_hw.machineGuid = regStr(HKEY_LOCAL_MACHINE,L"SOFTWARE\\Microsoft\\Cryptography",L"MachineGuid");
    g_hw.sysMfr   = trimws(regStr(HKEY_LOCAL_MACHINE,BIOS,L"SystemManufacturer"));
    g_hw.sysProd  = trimws(regStr(HKEY_LOCAL_MACHINE,BIOS,L"SystemProductName"));
    g_hw.boardMfr = trimws(regStr(HKEY_LOCAL_MACHINE,BIOS,L"BaseBoardManufacturer"));
    g_hw.boardProd= trimws(regStr(HKEY_LOCAL_MACHINE,BIOS,L"BaseBoardProduct"));
    g_hw.boardVer = trimws(regStr(HKEY_LOCAL_MACHINE,BIOS,L"BaseBoardVersion"));
    g_hw.biosVendor=trimws(regStr(HKEY_LOCAL_MACHINE,BIOS,L"BIOSVendor"));
    g_hw.biosVer  = trimws(regStr(HKEY_LOCAL_MACHINE,BIOS,L"BIOSVersion"));
    g_hw.biosDate = trimws(regStr(HKEY_LOCAL_MACHINE,BIOS,L"BIOSReleaseDate"));
    // computer / user name
    {wchar_t b[256]; DWORD n=256; if(GetComputerNameW(b,&n)) g_hw.host=b; else g_hw.host=L"\u2014";
     n=256; if(GetUserNameW(b,&n)) g_hw.user=b; else g_hw.user=L"\u2014";}
    // RAM
    {MEMORYSTATUSEX ms; ms.dwLength=sizeof(ms);
     if(GlobalMemoryStatusEx(&ms)){ double gb=ms.ullTotalPhys/1073741824.0; wchar_t b[64]; swprintf(b,64,L"%.1f Go",gb); g_hw.ram=b; } else g_hw.ram=L"\u2014";}
    // C: volume serial
    {DWORD ser=0; if(GetVolumeInformationW(L"C:\\",0,0,&ser,0,0,0,0)){ wchar_t b[32]; swprintf(b,32,L"%04X-%04X",HIWORD(ser),LOWORD(ser)); g_hw.volC=b; } else g_hw.volC=L"\u2014";}
    // network adapters (MAC)
    {ULONG sz=0; GetAdaptersInfo(0,&sz);
     if(sz){ std::vector<BYTE> buf(sz); PIP_ADAPTER_INFO ai=(PIP_ADAPTER_INFO)buf.data();
        if(GetAdaptersInfo(ai,&sz)==ERROR_SUCCESS){
            for(PIP_ADAPTER_INFO p=ai;p;p=p->Next){
                if(p->AddressLength!=6) continue;
                wchar_t m[32]; swprintf(m,32,L"%02X:%02X:%02X:%02X:%02X:%02X",
                    p->Address[0],p->Address[1],p->Address[2],p->Address[3],p->Address[4],p->Address[5]);
                wchar_t d[256]; MultiByteToWideChar(CP_ACP,0,p->Description,-1,d,256);
                g_hw.macAddr.push_back(m); g_hw.macDesc.push_back(d);
                g_hw.macTransport.push_back(std::wstring(L"\\Device\\Tcpip_")+a2w(p->AdapterName));
            }
        }
     }
    }
    // Serial Checker (bat-style) extras
    g_hw.chassisSerial=L"\u2014"; g_hw.smbiosUUID=L"\u2014"; g_hw.cpuSerial=L"\u2014";
    getDisks();
    parseSMBIOS();
    g_hw.ready=true;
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
// ---- modern vector nav icons (18px), drawn with GDI+ ----
static void navIcon(Graphics&g,int idx,int x,int y,Color c){
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    Pen p(c,1.7f); p.SetStartCap(LineCapRound);p.SetEndCap(LineCapRound); SolidBrush b(c);
    switch(idx){
    case 0: // dashboard: 4 tiles
        g.DrawRectangle(&p,x,y,7,7);g.DrawRectangle(&p,x+10,y,7,7);
        g.DrawRectangle(&p,x,y+10,7,7);g.DrawRectangle(&p,x+10,y+10,7,7);break;
    case 1: // clients: person
        g.DrawEllipse(&p,x+5,y+1,8,8);{GraphicsPath gp;gp.AddArc(x+1,y+11,16,14,180,180);g.DrawPath(&p,&gp);}break;
    case 2:{// services: gear
        g.DrawEllipse(&p,x+5,y+5,8,8);
        for(int a=0;a<8;a++){double r=a*3.14159/4;g.DrawLine(&p,(REAL)(x+9+cos(r)*8),(REAL)(y+9+sin(r)*8),(REAL)(x+9+cos(r)*10),(REAL)(y+9+sin(r)*10));}break;}
    case 3: // commandes: box
        {GraphicsPath gp;gp.AddLine(x+9,y+1,x+17,y+5);gp.AddLine(x+17,y+5,x+17,y+13);gp.AddLine(x+17,y+13,x+9,y+17);
         gp.AddLine(x+9,y+17,x+1,y+13);gp.AddLine(x+1,y+13,x+1,y+5);gp.CloseFigure();g.DrawPath(&p,&gp);
         g.DrawLine(&p,x+1,y+5,x+9,y+9);g.DrawLine(&p,x+17,y+5,x+9,y+9);g.DrawLine(&p,x+9,y+9,x+9,y+17);}break;
    case 4:{// serial checker: fingerprint
        for(int i=0;i<4;i++){int r=3+i*3;GraphicsPath gp;gp.AddArc(x+9-r,y+9-r,r*2,r*2,200,140);g.DrawPath(&p,&gp);}break;}
    case 5: case 8: // ASUS / MSI: chip
        g.DrawRectangle(&p,x+4,y+4,10,10);
        for(int i=0;i<3;i++){g.DrawLine(&p,x+6+i*3,y+1,x+6+i*3,y+4);g.DrawLine(&p,x+6+i*3,y+14,x+6+i*3,y+17);
            g.DrawLine(&p,x+1,y+6+i*3,x+4,y+6+i*3);g.DrawLine(&p,x+14,y+6+i*3,x+17,y+6+i*3);}break;
    case 6: case 7:{// ASRock / Gigabyte: motherboard
        g.DrawRectangle(&p,x+1,y+1,16,16);SolidBrush b2(c);
        g.FillRectangle(&b2,x+4,y+4,5,5);g.DrawRectangle(&p,x+11,y+4,3,8);g.DrawLine(&p,x+4,y+12,x+8,y+12);g.DrawLine(&p,x+4,y+14,x+8,y+14);break;}
    case 9:{// MAC address: network
        g.DrawEllipse(&p,x+7,y+1,4,4);g.DrawEllipse(&p,x,y+13,4,4);g.DrawEllipse(&p,x+14,y+13,4,4);
        g.DrawLine(&p,x+9,y+5,x+2,y+13);g.DrawLine(&p,x+9,y+5,x+16,y+13);break;}
    }
}
static int g_rowY; // running Y for info rows
static void infoRow(HDC dc,int x,int y,int w,const wchar_t*lab,const std::wstring&val,BOOL ok=TRUE){
    txt(dc,lab,x+18,y,230,34,C_MUT,fBody,DT_LEFT|DT_VCENTER);
    txt(dc,val.c_str(),x+250,y,w-250-110,34,C_TXT,fBold,DT_LEFT|DT_VCENTER);
    const wchar_t* s = ok?L"Accessible":L"Indisponible";
    COLORREF sc = ok?C_GREEN:RGB(255,107,119); COLORREF bgc= ok?RGB(22,42,30):RGB(44,20,22);
    SIZE sz;{HGDIOBJ of=SelectObject(dc,fSmall);GetTextExtentPoint32W(dc,s,(int)wcslen(s),&sz);SelectObject(dc,of);}
    int cwid=sz.cx+22, cxp=x+w-cwid-14;
    fillRound(dc,cxp,y+5,cwid,24,20,bgc);txt(dc,s,cxp,y+5,cwid,24,sc,fSmall,DT_CENTER|DT_VCENTER);
    HPEN pn=CreatePen(PS_SOLID,1,RGB(30,30,36));HGDIOBJ op=SelectObject(dc,pn);MoveToEx(dc,x+16,y+36,0);LineTo(dc,x+w-14,y+36);SelectObject(dc,op);DeleteObject(pn);
}
// one "bat-style" section: colored title, divider, then value rows
static void secTitle(HDC dc,int ix,int&y,int iw,const wchar_t*title,COLORREF c){
    txt(dc,title,ix,y,iw,20,c,fBold,DT_LEFT);y+=22;
    HPEN pn=CreatePen(PS_SOLID,1,RGB(40,40,46));HGDIOBJ op=SelectObject(dc,pn);
    MoveToEx(dc,ix,y,0);LineTo(dc,ix+iw,y);SelectObject(dc,op);DeleteObject(pn);y+=8;
}
static void kv2(HDC dc,int ix,int&y,int iw,const wchar_t*k,const std::wstring&a,const wchar_t*k2=0,const std::wstring&b=L""){
    txt(dc,k,ix,y,230,22,C_MUT,fSmall,DT_LEFT);
    txt(dc,a.c_str(),ix,y+18,iw/2-10,22,C_TXT,fBold,DT_LEFT);
    if(k2){ txt(dc,k2,ix+iw/2,y,230,22,C_MUT,fSmall,DT_LEFT);
            txt(dc,b.c_str(),ix+iw/2,y+18,iw/2-10,22,C_TXT,fBold,DT_LEFT); }
    y+=46;
}
// renders one hardware-tools page (nav 4..9) into the content area
void drawHardwarePage(HDC dc,int px,int py,int cwid,int ch,int nav){
    loadHWInfo();
    int yy=py+70, ph=ch-yy-30; if(ph<300)ph=300;
    fillRound(dc,px,yy,cwid,ph,13,C_PANEL);strokeRound(dc,px,yy,cwid,ph,13,C_LINE);
    int ix=px+22, iw=cwid-44, ry=yy+22;
    // card header
    {Graphics gg(dc);SolidBrush hb(Color(255,32,16,19));
     GraphicsPath gp;roundPath(gp,ix,ry,42,42,10);gg.FillPath(&hb,&gp);
     navIcon(gg,nav,ix+12,ry+12,Color(255,255,47,62));}
    txt(dc,NAVES[nav],ix+56,ry+2,iw-60,22,C_TXT,fH,DT_LEFT);
    const wchar_t* sub = (nav==4)?L"Sérials matériels de la machine (consultation, lecture seule)"
        : (nav==9)?L"Adaptateurs réseau et adresses physiques détectées"
        : L"Carte mère / BIOS — informations détectées";
    txt(dc,sub,ix+56,ry+24,iw-60,16,C_MUT,fSmall,DT_LEFT);
    int y=ry+62;
    const COLORREF C_MAG=RGB(197,107,224);
    if(nav==4){ // Serial Checker — same categories as the .bat
        secTitle(dc,ix,y,iw,L"DISK NUMBER",C_RED);
        if(g_hw.diskModel.empty()) kv2(dc,ix,y,iw,L"Model",L"\u2014",L"SerialNumber",L"\u2014");
        else for(size_t i=0;i<g_hw.diskModel.size();i++) kv2(dc,ix,y,iw,L"Model",g_hw.diskModel[i],L"SerialNumber",g_hw.diskSerial[i]);
        secTitle(dc,ix,y,iw,L"MOTHERBOARD",C_MAG);
        kv2(dc,ix,y,iw,L"Manufacturer",g_hw.sysMfr,L"Model",g_hw.sysProd);
        secTitle(dc,ix,y,iw,L"CHASSIS",C_GREEN);
        kv2(dc,ix,y,iw,L"SerialNumber",g_hw.chassisSerial);
        secTitle(dc,ix,y,iw,L"SMBIOS",C_BLUE);
        kv2(dc,ix,y,iw,L"UUID",g_hw.smbiosUUID);
        secTitle(dc,ix,y,iw,L"CPU",C_RED);
        kv2(dc,ix,y,iw,L"SerialNumber",g_hw.cpuSerial);
        secTitle(dc,ix,y,iw,L"MAC",C_GREEN);
        if(g_hw.macAddr.empty()) kv2(dc,ix,y,iw,L"Physical Address",L"\u2014",L"Transport Name",L"\u2014");
        else for(size_t i=0;i<g_hw.macAddr.size() && y<yy+ph-60;i++) kv2(dc,ix,y,iw,L"Physical Address",g_hw.macAddr[i],L"Transport Name",g_hw.macTransport[i]);
    } else if(nav==9){ // MAC Address — network
        if(g_hw.macAddr.empty()){ txt(dc,L"Aucun adaptateur réseau détecté.",ix,y,iw,24,C_MUT,fBody,DT_LEFT); }
        else for(size_t i=0;i<g_hw.macAddr.size() && y<yy+ph-60;i++) infoRow(dc,ix,y,iw,g_hw.macDesc[i].c_str(),g_hw.macAddr[i]),y+=40;
    } else { // ASUS/ASRock/Gigabyte/MSI — board/BIOS
        const wchar_t* vendor=NAVES[nav];
        std::wstring lo=g_hw.boardMfr; for(auto&c:lo)c=towlower(c);
        std::wstring vlo=vendor; for(auto&c:vlo)c=towlower(c);
        bool match = lo.find(vlo)!=std::wstring::npos;
        std::wstring det = match?(std::wstring(L"Oui — carte ")+vendor+L" détectée"):std::wstring(L"Non — carte détectée : "+g_hw.boardMfr);
        infoRow(dc,ix,y,iw,L"Correspondance",det,match);y+=40;
        infoRow(dc,ix,y,iw,L"Fabricant carte mère",g_hw.boardMfr);y+=40;
        infoRow(dc,ix,y,iw,L"Modèle carte mère",g_hw.boardProd);y+=40;
        infoRow(dc,ix,y,iw,L"Version carte mère",g_hw.boardVer);y+=40;
        infoRow(dc,ix,y,iw,L"BIOS",g_hw.biosVendor+L"  "+g_hw.biosVer);y+=40;
        infoRow(dc,ix,y,iw,L"Date BIOS",g_hw.biosDate);y+=40;
    }
    txt(dc,L"Consultation et diagnostic uniquement — aucun identifiant matériel n'est modifié.",
        ix,yy+ph-28,iw,18,RGB(96,96,104),fSmall,DT_LEFT);
}

void paintDash(HDC dc,RECT cr){
    int cw=cr.right,ch=cr.bottom;
    HBRUSH bg=CreateSolidBrush(C_BG);FillRect(dc,&cr,bg);DeleteObject(bg);
    // ---- sidebar ----
    RECT sb={0,0,SIDEW,ch};HBRUSH sbr=CreateSolidBrush(C_SIDE);FillRect(dc,&sb,sbr);DeleteObject(sbr);
    {HPEN p=CreatePen(PS_SOLID,1,C_LINE);HGDIOBJ op=SelectObject(dc,p);MoveToEx(dc,SIDEW,0,0);LineTo(dc,SIDEW,ch);SelectObject(dc,op);DeleteObject(p);}
    drawLogo(dc,16,14,38);
    txt(dc,L"TMS",64,20,60,26,C_TXT,fBrand,DT_LEFT);
    txt(dc,L"Service's",108,20,120,26,C_RED,fBrand,DT_LEFT);
    {HPEN p=CreatePen(PS_SOLID,1,C_LINE);HGDIOBJ op=SelectObject(dc,p);MoveToEx(dc,14,60,0);LineTo(dc,SIDEW-14,60);SelectObject(dc,op);DeleteObject(p);}
    // two sections: MENU PRINCIPAL (0-4) then HARDWARE TOOLS (5-10)
    struct{const wchar_t*h;int a,b;} secs[2]={{L"MENU PRINCIPAL",0,NAV_HW0},{L"HARDWARE TOOLS",NAV_HW0,NAVN}};
    int ny=74;
    for(int s=0;s<2;s++){
        txt(dc,secs[s].h,24,ny,180,16,RGB(90,90,98),fSmall,DT_LEFT); ny+=24;
        for(int i=secs[s].a;i<secs[s].b;i++){
            bool sel=(i==g_nav), hov=(i==g_navHover && !sel);
            rNav[i]={12,ny,SIDEW-12,ny+38};
            if(sel){ fillRound(dc,12,ny,SIDEW-24,38,9,RGB(40,15,19));
                HBRUSH rb=CreateSolidBrush(C_RED);RECT bar={12,ny+8,15,ny+30};FillRect(dc,&bar,rb);DeleteObject(rb);}
            else if(hov){ fillRound(dc,12,ny,SIDEW-24,38,9,RGB(22,22,27)); }
            COLORREF icol = sel?C_RED:(hov?C_TXT:RGB(150,150,158));
            {Graphics gg(dc); navIcon(gg,i,22,ny+10,Color(255,GetRValue(icol),GetGValue(icol),GetBValue(icol)));}
            txt(dc,NAVES[i],50,ny,SIDEW-76,38,sel?C_TXT:(hov?RGB(210,210,216):RGB(156,156,164)),fNav,DT_LEFT|DT_VCENTER);
            if(i==1)txt(dc,L"142",0,ny,SIDEW-26,38,C_MUT,fSmall,DT_RIGHT|DT_VCENTER);
            if(i==3)txt(dc,L"8",0,ny,SIDEW-26,38,C_MUT,fSmall,DT_RIGHT|DT_VCENTER);
            ny+=42;
        }
        ny+=10;
    }
    // ---- topbar ----
    RECT tb={SIDEW,0,cw,TOPH};HBRUSH tbr=CreateSolidBrush(RGB(14,14,16));FillRect(dc,&tb,tbr);DeleteObject(tbr);
    {HPEN p=CreatePen(PS_SOLID,1,C_LINE);HGDIOBJ op=SelectObject(dc,p);MoveToEx(dc,SIDEW,TOPH,0);LineTo(dc,cw,TOPH);SelectObject(dc,op);DeleteObject(p);}
    // custom window controls (frameless): minimize / maximize-restore / close
    rWClose={cw-40,6,cw-8,30}; rWMax={cw-76,6,cw-44,30}; rWMin={cw-112,6,cw-80,30};
    {Graphics gg(dc);gg.SetSmoothingMode(SmoothingModeAntiAlias);
     Pen gp(Color(255,185,185,192),1.5f);gp.SetStartCap(LineCapRound);gp.SetEndCap(LineCapRound);
     int my=rWMin.top+(rWMin.bottom-rWMin.top)/2; gg.DrawLine(&gp,rWMin.left+9,my,rWMin.right-9,my); // min
     if(g_max){ gg.DrawRectangle(&gp,rWMax.left+9,rWMax.top+10,9,9); gg.DrawRectangle(&gp,rWMax.left+12,rWMax.top+7,9,9); }
     else gg.DrawRectangle(&gp,rWMax.left+10,rWMax.top+8,12,10); // max square
     Pen xp(Color(255,224,120,126),1.6f);xp.SetStartCap(LineCapRound);xp.SetEndCap(LineCapRound);
     int cx0=rWClose.left+11,cy0=rWClose.top+8; gg.DrawLine(&xp,cx0,cy0,cx0+10,cy0+10);gg.DrawLine(&xp,cx0,cy0+10,cx0+10,cy0);}
    // user + logout (left of the window controls)
    int lx=cw-130-120; rLogout={lx,16,lx+120,44};
    fillRound(dc,lx,16,120,28,8,RGB(20,20,24));strokeRound(dc,lx,16,120,28,8,C_LINE);
    txt(dc,L"Déconnexion",lx,16,120,28,RGB(178,178,185),fSmall,DT_CENTER|DT_VCENTER);
    int ax=lx-150; fillRound(dc,ax,12,36,36,36,C_RED2);
    txt(dc,L"A",ax,12,36,36,RGB(255,255,255),fH,DT_CENTER|DT_VCENTER);
    txt(dc,L"admin",ax+44,12,110,18,C_TXT,fBold,DT_LEFT);
    txt(dc,L"Administrateur",ax+44,30,110,16,C_MUT,fSmall,DT_LEFT);

    // ---- content ----
    int px=SIDEW+28, py=TOPH+24, cwid=cw-px-28;
    bool biz=(g_nav<NAV_HW0);
    txt(dc,NAVES[g_nav],px,py,500,30,C_TXT,fTitle,DT_LEFT);
    std::wstring crumb=std::wstring(L"TMS  /  ")+(biz?L"Gestion":L"Hardware Tools")+L"  /  "+NAVES[g_nav];
    txt(dc,crumb.c_str(),px,py+34,500,18,C_MUT,fSmall,DT_LEFT);
    if(biz){ // business action buttons
        int bw=160,bx=cw-28-bw; fillRound(dc,bx,py+2,bw,38,9,C_RED);
        txt(dc,L"+  Nouvelle commande",bx,py+2,bw,38,RGB(255,255,255),fBold,DT_CENTER|DT_VCENTER);
        int ex=bx-130; fillRound(dc,ex,py+2,120,38,9,C_PANEL);strokeRound(dc,ex,py+2,120,38,9,C_LINE);
        txt(dc,L"Exporter",ex,py+2,120,38,RGB(214,214,219),fBold,DT_CENTER|DT_VCENTER);
    }

    if(g_nav>=NAV_HW0){ drawHardwarePage(dc,px,py,cwid,ch,g_nav); return; } // Hardware Tools pages

    if(g_nav!=0){ // business sections placeholder (Clients/Services/Commandes)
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
        SetWindowLongPtrW(g_hwnd,GWL_EXSTYLE,ex&~WS_EX_LAYERED);   // opaque, frameless (no white title bar)
        SetWindowLongPtrW(g_hwnd,GWL_STYLE,WS_POPUP|WS_MINIMIZEBOX);
        SetWindowRgn(g_hwnd,NULL,TRUE);
        g_max=0;
        int w=1180,h=760;
        SetWindowPos(g_hwnd,0,(sw-w)/2,(sh-h)/2,w,h,SWP_FRAMECHANGED|SWP_NOZORDER);
        ShowWindow(g_hwnd,SW_SHOW);SetForegroundWindow(g_hwnd);InvalidateRect(g_hwnd,0,TRUE);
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
    g_screen=0;g_nav=0;g_loading=0;g_navHover=-1;
    g_pass[0]=0;g_pwLen=0;
    applyWindowMode(0);
    startFadeIn();
}
void toggleMax(HWND h){
    if(g_max){ShowWindow(h,SW_RESTORE);g_max=0;} else {ShowWindow(h,SW_MAXIMIZE);g_max=1;}
    InvalidateRect(h,0,TRUE);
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
        POINT pt={GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&pt);
        // frameless login: drag by the top strip of the card (above the fields, not on buttons)
        if(g_screen==0){
            if(pt.y<MARGIN+70 && !PtInRect(&rClose,pt) && !PtInRect(&rMin,pt)
               && !PtInRect(&rEmail,pt) && !PtInRect(&rPass,pt)) return HTCAPTION;
        } else { // dashboard: drag by the top bar / logo area
            bool onCtl=PtInRect(&rWMin,pt)||PtInRect(&rWMax,pt)||PtInRect(&rWClose,pt)||PtInRect(&rLogout,pt);
            if(!onCtl && ((pt.y<TOPH && pt.x>SIDEW) || (pt.x<SIDEW && pt.y<60))) return HTCAPTION;
        }
        return HTCLIENT;}
    case WM_MOUSEMOVE:{
        POINT pt={GET_X_LPARAM(l),GET_Y_LPARAM(l)};
        if(g_screen==0){
            int hv=PtInRect(&rLoginBtn,pt)?1:0;
            BOOL hand=hv||PtInRect(&rLang,pt)||PtInRect(&rForgot,pt)||PtInRect(&rClose,pt)||PtInRect(&rMin,pt);
            SetCursor(LoadCursor(0,hand?IDC_HAND:IDC_ARROW));
            if(hv!=g_hoverLogin){g_hoverLogin=hv;renderLogin(h);}
        } else { // dashboard: sidebar hover + hand cursor on clickables
            int hv=-1; for(int i=0;i<g_navCount;i++) if(PtInRect(&rNav[i],pt)){hv=i;break;}
            BOOL hand=(hv>=0)||PtInRect(&rLogout,pt)||PtInRect(&rWMin,pt)||PtInRect(&rWMax,pt)||PtInRect(&rWClose,pt);
            SetCursor(LoadCursor(0,hand?IDC_HAND:IDC_ARROW));
            if(hv!=g_navHover){g_navHover=hv;InvalidateRect(h,0,FALSE);}
        }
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
            if(PtInRect(&rWClose,pt)){DestroyWindow(h);return 0;}
            if(PtInRect(&rWMin,pt)){ShowWindow(h,SW_MINIMIZE);return 0;}
            if(PtInRect(&rWMax,pt)){toggleMax(h);return 0;}
            if(PtInRect(&rLogout,pt)){doLogout();return 0;}
            for(int i=0;i<g_navCount;i++)if(PtInRect(&rNav[i],pt)){g_nav=i;InvalidateRect(h,0,TRUE);break;}
        }
        return 0;}
    case WM_LBUTTONDBLCLK:
        if(g_screen==1){POINT pt={GET_X_LPARAM(l),GET_Y_LPARAM(l)};
            if(pt.y<TOPH && pt.x>SIDEW && !PtInRect(&rWMin,pt)&&!PtInRect(&rWMax,pt)&&!PtInRect(&rWClose,pt)&&!PtInRect(&rLogout,pt)) toggleMax(h);}
        return 0;
    case WM_KEYDOWN:
        if(w==VK_RETURN && g_screen==0 && !g_loading)tryLogin();
        return 0;
    case WM_GETMINMAXINFO:{
        MINMAXINFO*mm=(MINMAXINFO*)l;
        HMONITOR mon=MonitorFromWindow(h,MONITOR_DEFAULTTONEAREST);MONITORINFO mi;mi.cbSize=sizeof(mi);
        if(GetMonitorInfoW(mon,&mi)){
            mm->ptMaxPosition.x=mi.rcWork.left-mi.rcMonitor.left;
            mm->ptMaxPosition.y=mi.rcWork.top-mi.rcMonitor.top;
            mm->ptMaxSize.x=mi.rcWork.right-mi.rcWork.left;
            mm->ptMaxSize.y=mi.rcWork.bottom-mi.rcWork.top;}
        mm->ptMinTrackSize.x=940;mm->ptMinTrackSize.y=620;
        return 0;}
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
