#include "l4n_plugin.h"
#include "SourceViewmodel.h"

// Only the x86 compiler and L4N header are required (no Windows SDK).
using TickProc=void(__stdcall*)(void*,unsigned,unsigned,unsigned);
struct LocalTime { unsigned short y,mo,dow,d,h,m,s,ms; };
extern "C" {
__declspec(dllimport) void* __stdcall GetModuleHandleW(const wchar_t*);
__declspec(dllimport) void* __stdcall GetProcAddress(void*,const char*);
__declspec(dllimport) unsigned __stdcall GetModuleFileNameW(void*,wchar_t*,unsigned);
__declspec(dllimport) unsigned __stdcall GetCurrentThreadId();
__declspec(dllimport) unsigned __stdcall GetTickCount();
__declspec(dllimport) void __stdcall GetLocalTime(LocalTime*);
__declspec(dllimport) void* __stdcall CreateFileW(const wchar_t*,unsigned,unsigned,void*,unsigned,unsigned,void*);
__declspec(dllimport) int __stdcall CloseHandle(void*);
__declspec(dllimport) int __stdcall WriteFile(void*,const void*,unsigned,unsigned*,void*);
__declspec(dllimport) unsigned __stdcall SetTimer(void*,unsigned,unsigned,TickProc);
__declspec(dllimport) int __stdcall KillTimer(void*,unsigned);
__declspec(dllimport) int __cdecl wsprintfA(char*,const char*,...);
int __cdecl atexit(void(__cdecl*)()){return 0;}
int _fltused=0;
}
namespace {
using namespace viewmodel;
void *self;
U timer,owner;
bool stopped,busy;
wchar_t logFile[1024];
void initLog(){
    if(logFile[0])return;
    U n=GetModuleFileNameW(self,logFile,990);
    if(n==0 || n>=990){logFile[0]=0;return;}
    while(n && logFile[n-1]!=L'\\')--n;
    for(wchar_t c:L"L4NViewmodelDamage.log")logFile[n++]=c;
}
template<typename... A>
void note(const char* fmt,A... args) {
    initLog();
    void* f=CreateFileW(logFile,4,3,nullptr,4,128,nullptr); // FILE_APPEND_DATA, OPEN_ALWAYS
    if(f==reinterpret_cast<void*>(-1))return;
    LocalTime t;
    GetLocalTime(&t);
    char b[1024];
    int n=wsprintfA(b,"%04u-%02u-%02u %02u:%02u:%02u.%03u ",t.y,t.mo,t.d,t.h,t.m,t.s,t.ms);
    n+=wsprintfA(b+n,fmt,args...);
    b[n++]='\r';b[n++]='\n';
    U written;
    WriteFile(f,b,n,&written,nullptr);
    CloseHandle(f);
}
bool matches(void* module,U stamp,U bytes) {
    const Byte* b=static_cast<const Byte*>(module);
    if(!b || b[0]!='M'||b[1]!='Z')return false;
    U off=*reinterpret_cast<const U*>(b+60);
    if(off>4096)return false;
    const U* pe=reinterpret_cast<const U*>(b+off);
    return pe[0]==0x4550 && pe[2]==stamp && pe[20]==bytes;
}
void* query(void* module,const char* name) {
    using Factory=void*(__cdecl*)(const char*,int*);
    auto fn=reinterpret_cast<Factory>(GetProcAddress(module,"CreateInterface"));
    return fn?fn(name,nullptr):nullptr;
}
Interfaces api{};
constinit Reader reader{};
void *eng,*cli,*mat;
Result connect() {
    void* e=GetModuleHandleW(L"engine.dll");
    void* c=GetModuleHandleW(L"client.dll");
    void* m=GetModuleHandleW(L"materialsystem.dll");
    if(!e || !c || !m)return Waiting;
    if(e==eng && c==cli && m==mat)return OK;
    if(!matches(e,0x6afcb59c,0x73f000) || !matches(c,0x6afcccab,0x963000) ||
       !matches(m,0x6a440dbf,0x13d000))return Version;
    api.engine=query(e,"VEngineClient013");
    api.entities=query(c,"VClientEntityList003");
    api.materials=query(m,"VMaterialSystem080");
    if(!api.engine || !api.entities || !api.materials)return Unavailable;
    eng=e;cli=c;mat=m;
    reader.last=nullptr;
    note("02 INTERFACES_OK engine013 entities003 material080");
    return OK;
}
int lastStatus=-1,lastStage=-1,lastMask=-1;
Sample prev{};
U lastReport,writeTime,lastCheck,lastAudit,lastRetry,lastTick,lastReset;
bool tried;
volatile int marker;
void status(Result r,Sample s,int at,U now) {
    if(lastStatus!=int(r)||now-lastReport>=30000) {
        note("STATUS %s slot=%d team=%d hp=%d down=%d fields=%d/%d/%d part=%d",
            messages[r],s.id,s.team,s.hp,s.down,reader.fields.hp,reader.fields.down,reader.fields.team,at);
        lastReport=now;
    }
    lastStatus=r;
    lastStage=-1;
    lastMask=-1;
}
void update(U now) {
    marker=1;
    if(!lastTick)note("01 TICK_OK tid=%u",GetCurrentThreadId());
    else if(now-lastTick>=5000)note("TICK_GAP ms=%u (loading or inactive window possible)",now-lastTick);
    lastTick=now;
    Sample s{};
#ifdef L4N_VM_FIXTURE
    auto r=OK;
#else
    auto r=connect();
#endif
    if(r!=OK){status(r,s,-1,now);return;}
    marker=2;
    auto* old=reader.last;
    r=reader.read(api,s);
    if(r!=OK){status(r,s,-1,now);return;}
    if(old!=reader.last)
        note("03 FIELDS_OK hp=%d down=%d team=%d",reader.fields.hp,reader.fields.down,reader.fields.team);
    auto stage=damage::stage(s.hp,s.down!=0);
    bool change=prev.id!=s.id || lastStage!=int(stage) || lastStatus!=OK;
    bool hpChanged=prev.hp!=s.hp || prev.down!=s.down;
    if(lastStatus>=NoMaterial && lastStatus<=MissingVar && now-lastRetry<2000)return;
    if(!change && !hpChanged && now-lastCheck<200)return;
    lastCheck=now;
    if(!tried) {
        note("04 FIRST_SAMPLE slot=%d hp=%d down=%d team=%d looking up R6 materials",s.id,s.hp,s.down,s.team);
        tried=true;
    }
    marker=3;
    MaterialSet set;
    int at=-1;
    r=set.bind(api,at);
    if(r!=OK){lastRetry=now;status(r,s,at,now);return;}
    marker=4;
    // Periodically invalidate only the diagnostic latch. A VMT must execute
    // again before its new seen value can be counted as a successful bind.
    bool audit=change || now-lastAudit>=10000;
    Masks masks{};
    set.apply(stage,audit,masks);
    marker=5;
    if(!change && (!lastReset || now-lastReset>=2000) &&
       (strcmp(masks.goal,masks.beforeInput) || strcmp(masks.goal,masks.beforeAlpha))) {
        note("RESET_DETECTED want=%s before_input=%s before_alpha=%s repaired_input=%s repaired_alpha=%s",
             masks.goal,masks.beforeInput,masks.beforeAlpha,masks.input,masks.alpha);
        lastReset=now;
    }
    if(audit){lastAudit=writeTime=now;lastMask=-1;}
    int verdict=0;
    if(strcmp(masks.input,masks.goal))verdict=1;
    else if(strcmp(masks.alpha,masks.goal))verdict=2;
    else if(strcmp(masks.seen,masks.goal))verdict=3;
    if(change || hpChanged || verdict==1 || verdict==2) {
        if(change || verdict!=lastMask || now-lastReport>=500 || prev.down!=s.down) {
            note("05 %s slot=%d hp=%d down=%d state=%s want=%s set=%s alpha=%s",
                 change?"APPLY":"SAMPLE",s.id,s.hp,s.down,states[stage],masks.goal,masks.input,masks.alpha);
            lastReport=now;
        }
    }
    if(verdict<3 || now-writeTime>=800) {
        if(lastMask!=verdict || now-lastReport>=15000) {
            const char* verdicts[]={"PROXY_OK","WRITE_MISMATCH","ALPHA_MISMATCH","NO_OR_PARTIAL_BIND"};
            note("06 %s slot=%d hp=%d down=%d state=%s want=%s set=%s seen=%s alpha=%s age_ms=%u",
                 verdicts[verdict],s.id,s.hp,s.down,states[stage],masks.goal,masks.input,masks.seen,
                 masks.alpha,now-writeTime);
            lastReport=now;
        }
        lastMask=verdict;
    }
    lastStatus=OK;
    prev=s;lastStage=stage;
}
void __stdcall tick(void*,U,U id,U) {
    if(busy || stopped || id!=timer || GetCurrentThreadId()!=owner)return;
    busy=true;
    __try {update(GetTickCount());}
    __except(1) {
        stopped=true;
        KillTimer(nullptr,timer);
        note("DISABLED SDK_EXCEPTION step=%d",int(marker));
    }
    busy=false;
}
void start(const char* via) {
    if(stopped)return;
    const U tid=GetCurrentThreadId();
    if(!timer) {
        owner=tid;
        // Thread timer only. No worker thread may access Source entities or materials.
        timer=SetTimer(nullptr,0,60,tick);
    }
    note("00 %s via=%s tid=%u owner=%u",timer?"TIMER_ARMED":"TIMER_FAILED",via,tid,owner);
}
class Plugin final:public IL4NPlugin {
public:
    static void operator delete(void*) noexcept {}
    const char* GetName() override {return "L4NViewmodelDamage";}
    const char* GetVersion() override {return "0.6.0-test";}
    void OnGameLaunch() override {start("OnGameLaunch");}
    void OnD3DDeviceCreated(void*,bool) override {start("OnD3DDeviceCreated");}
};
}
extern "C" __declspec(dllexport) IL4NPlugin* GetL4NPluginInstance() {
    static Plugin plugin;
    note("=== L4NViewmodelDamage 0.6.0-test loaded tid=%u ===",GetCurrentThreadId());
    return &plugin;
}
extern "C" int __stdcall Entry(void* module,unsigned reason,void* reserved) {
    if(reason==1)self=module;
    if(reason==0 && !reserved) {
        stopped=true;
        if(timer && owner==GetCurrentThreadId())KillTimer(nullptr,timer);
    }
    return 1;
}
